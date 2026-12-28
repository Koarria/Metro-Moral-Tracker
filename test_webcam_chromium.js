'use strict';
// Pixel-level transparency and real JS/CSS/CSP test, using a fresh headless
// Chromium/Edge profile. No npm dependencies or live game required.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');
const {spawn} = require('node:child_process');
const http = require('node:http');
const {inflateSync} = require('node:zlib');
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
const browserPath = [
  process.env.CHROMIUM_EXE,
  ...[process.env['ProgramFiles(x86)'],process.env.ProgramFiles,process.env.ProgramW6432]
    .filter(Boolean).flatMap(dir=>[path.join(dir,'Microsoft','Edge','Application','msedge.exe'),
                                  path.join(dir,'Google','Chrome','Application','chrome.exe')]),
  '/usr/bin/chromium','/usr/bin/google-chrome'
].filter(Boolean).find(file=>fs.existsSync(file));

async function until(fn, timeout=10000) {
  const end=Date.now()+timeout;
  do { const value=await fn();if(value)return value;await delay(60); } while(Date.now()<end);
  throw new Error('Timed out waiting for browser state');
}
function rgbaPngBounds(base64) {
  const b=Buffer.from(base64,'base64');
  assert.equal(b.toString('hex',0,8),'89504e470d0a1a0a');
  const w=b.readUInt32BE(16),h=b.readUInt32BE(20);
  assert.equal(b[24],8);assert.equal(b[25],6);assert.equal(b[28],0);
  const chunks=[];
  for(let i=8;i<b.length;) {
    const n=b.readUInt32BE(i),type=b.toString('ascii',i+4,i+8);
    if(type==='IDAT')chunks.push(b.subarray(i+8,i+8+n));
    i+=12+n;
  }
  const pixels=inflateSync(Buffer.concat(chunks));
  const stride=w*4;
  assert.equal(pixels.length,(stride+1)*h);
  let prev=Buffer.alloc(stride);
  let left=w,top=h,right=-1,bottom=-1,opaque=0;
  const paeth=(a,b,c)=>{const p=a+b-c,pa=Math.abs(p-a),pb=Math.abs(p-b),pc=Math.abs(p-c);return pa<=pb&&pa<=pc?a:pb<=pc?b:c;};
  for(let y=0;y<h;y++) {
    const offset=y*(stride+1),filter=pixels[offset];
    const row=Buffer.alloc(stride);
    for(let i=0;i<stride;i++) {
      const a=i>=4?row[i-4]:0,up=prev[i],c=i>=4?prev[i-4]:0;
      const f=[0,a,up,Math.floor((a+up)/2),paeth(a,up,c)][filter];
      assert.notEqual(f,undefined);
      row[i]=(pixels[offset+1+i]+f)&255;
    }
    for(let x=0;x<w;x++){
      const alpha=row[4*x+3];
      if(alpha){left=Math.min(left,x);top=Math.min(top,y);right=Math.max(right,x);bottom=Math.max(bottom,y);}
      if(alpha===255)opaque++;
    }
    prev=row;
  }
  assert.ok(opaque>0,'Text must contain opaque pixels');
  return {w,h,left,top,right,bottom};
}

test('real Chromium: transparent pixels, colors, layout, live net points and stale reset', {
  timeout:60000, skip:!browserPath && !process.env.REQUIRE_CHROMIUM
}, async()=>{
  assert.ok(browserPath,'No installed Chromium/Edge browser');
  assert.equal(typeof WebSocket,'function','Node 22+ required');
  let sample={available:true,score:42,threshold:110};
  const routes={'/webcam':['webcam.html','text/html; charset=utf-8'],
                '/webcam.css':['webcam.css','text/css; charset=utf-8'],
                '/webcam.js':['webcam.js','application/javascript; charset=utf-8']};
  const server=http.createServer((req,res)=>{
    const pathname=req.url.split('?')[0];
    res.setHeader('Cache-Control','no-store');
    res.setHeader('Content-Security-Policy',"default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; img-src 'self'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'");
    if(pathname==='/counter-state'){
      res.setHeader('Content-Type','application/json; charset=utf-8');res.end(JSON.stringify(sample));
    }else if(routes[pathname]) {
      const [file,mime]=routes[pathname];res.setHeader('Content-Type',mime);res.end(fs.readFileSync(path.join(__dirname,file)));
    }else{res.statusCode=404;res.end();}
  });
  const dir=fs.mkdtempSync(path.join(os.tmpdir(),'metro-webcam-test-'));
  let proc,socket;
  try {
    await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
    const base='http://127.0.0.1:'+server.address().port;
    proc=spawn(browserPath,['--headless=new','--disable-gpu','--no-first-run','--no-default-browser-check',
      '--disable-background-networking','--disable-extensions','--remote-debugging-port=0',
      '--user-data-dir='+dir,'about:blank'],{stdio:'ignore',windowsHide:true});
    let launchError;
    proc.on('error',e=>{launchError=e;});
    const port=await until(()=>{
      if(launchError)throw launchError;
      if(proc.exitCode!==null)throw new Error('Browser exited '+proc.exitCode);
      try{return fs.readFileSync(path.join(dir,'DevToolsActivePort'),'utf8').split(/\r?\n/)[0];}catch{return null;}
    },20000);
    const target=await until(async()=>{
      const reply=await fetch('http://127.0.0.1:'+port+'/json/list').catch(()=>null);
      if(!reply?.ok)return null;
      return (await reply.json()).find(t=>t.type==='page');
    });
    socket=new WebSocket(target.webSocketDebuggerUrl);
    const pending=new Map(),exceptions=[];
    let next=0;
    socket.addEventListener('message',e=>{
      const msg=JSON.parse(e.data);
      if(msg.method==='Runtime.exceptionThrown')exceptions.push(msg.params.exceptionDetails.text);
      if(msg.id&&pending.has(msg.id)){
        const {resolve,reject,timer}=pending.get(msg.id);pending.delete(msg.id);clearTimeout(timer);
        if(msg.error)reject(new Error(JSON.stringify(msg.error)));else resolve(msg.result);
      }
    });
    await new Promise((resolve,reject)=>{socket.addEventListener('open',resolve,{once:true});socket.addEventListener('error',reject,{once:true});});
    const cdp=(method,params={})=>new Promise((resolve,reject)=>{
      const id=++next;
      const timer=setTimeout(()=>{pending.delete(id);reject(new Error('CDP timeout: '+method));},8000);
      pending.set(id,{resolve,reject,timer});
      socket.send(JSON.stringify({id,method,params}));
    });
    const evaluate=async expression=>{
      try{return (await cdp('Runtime.evaluate',{expression,returnByValue:true})).result.value;}
      catch(e){if(/context|navigat/i.test(e.message))return undefined;throw e;}
    };
    await cdp('Runtime.enable');
    await cdp('Page.enable');
    await cdp('Emulation.setDeviceMetricsOverride',{width:640,height:128,deviceScaleFactor:1,mobile:false});
    await cdp('Emulation.setDefaultBackgroundColorOverride',{color:{r:0,g:0,b:0,a:0}});
    async function check(url,expected,color,size){
      await cdp('Page.navigate',{url:base+url});
      await until(async()=>await evaluate('location.href === '+JSON.stringify(base+url)+' && document.getElementById("counter")?.textContent === '+JSON.stringify(expected)));
      const style=await evaluate('(()=>{const e=document.getElementById("counter"),s=getComputedStyle(e); return [s.color,s.fontSize,s.backgroundColor,document.body.children.length]})()');
      assert.equal(style[0],color);
      if(size!==null) assert.ok(Math.abs(parseFloat(style[1])-size)<.1,'Unexpected font size '+style[1]);
      else assert.ok(parseFloat(style[1])>0&&parseFloat(style[1])<=96,'Unexpected fitted size '+style[1]);
      assert.equal(style[2],'rgba(0, 0, 0, 0)');
      // Only a single visible text element, no controls or task panel.
      assert.equal(style[3],1);
      const screenshot=await cdp('Page.captureScreenshot',{format:'png',captureBeyondViewport:false});
      const b=rgbaPngBounds(screenshot.data);
      assert.equal(b.w,640);assert.equal(b.h,128);
      assert.ok(b.left>0&&b.top>0&&b.right<639&&b.bottom<127,'Text clipped or background opaque: '+JSON.stringify(b));
    }
    await check('/webcam','42 / 110','rgb(255, 255, 255)',52);
    await check('/webcam?color=00ff99&size=64&label=1&outline=0','Erhalten 42 / 110','rgb(0, 255, 153)',60.8);
    sample={available:true,score:-3,threshold:110};
    await until(async()=>await evaluate('document.getElementById("counter").textContent === "Erhalten -3 / 110"'));
    sample={available:false,score:null,threshold:110};
    await until(async()=>await evaluate('document.getElementById("counter").textContent === "Erhalten — / 110"'));
    sample={available:true,score:147,threshold:110};
    await check('/webcam?color=abcdef&size=160&label=1','Erhalten 147 / 110','rgb(171, 205, 239)',60.8);
    const suffix='für das gute Ende & mehr';
    const longSuffix='W'.repeat(64);
    await check('/webcam?color=00ff99&size=100&label=1&suffix='+encodeURIComponent(suffix),
                'Erhalten 147 / 110 '+suffix,'rgb(0, 255, 153)',null);
    await check('/webcam?size=160&suffix='+encodeURIComponent(longSuffix),
                '147 / 110 '+longSuffix,'rgb(255, 255, 255)',null);
    const before=await evaluate('parseFloat(getComputedStyle(document.getElementById("counter")).fontSize)');
    await cdp('Emulation.setDeviceMetricsOverride',{width:320,height:128,deviceScaleFactor:1,mobile:false});
    await until(async()=>await evaluate('parseFloat(getComputedStyle(document.getElementById("counter")).fontSize) < '+before));
    sample={available:true,score:-123,threshold:110};
    await until(async()=>await evaluate('document.getElementById("counter").textContent === '+JSON.stringify('-123 / 110 '+longSuffix)));
    const resized=rgbaPngBounds((await cdp('Page.captureScreenshot',{format:'png',captureBeyondViewport:false})).data);
    assert.equal(resized.w,320);
    assert.ok(resized.left>0&&resized.right<319&&resized.top>0&&resized.bottom<127,'Resized text clipped: '+JSON.stringify(resized));
    await cdp('Emulation.setDeviceMetricsOverride',{width:640,height:128,deviceScaleFactor:1,mobile:false});
    const literal='<b>Good & Ending</b>';
    await check('/webcam?suffix='+encodeURIComponent(literal),'-123 / 110 '+literal,'rgb(255, 255, 255)',null);
    assert.equal(await evaluate('document.getElementById("counter").children.length'),0);
    const prefix='Moralpunkte: <b> & 🎉';
    await check('/webcam?prefix='+encodeURIComponent(prefix)+'&suffix='+encodeURIComponent(suffix),
                prefix+' -123 / 110 '+suffix,'rgb(255, 255, 255)',null);
    assert.equal(await evaluate('document.getElementById("counter").children.length'),0);
    await check('/webcam?prefix='+encodeURIComponent('W'.repeat(64))+'&size=160',
                'W'.repeat(64)+' -123 / 110','rgb(255, 255, 255)',null);
    await check('/webcam?prefix='+encodeURIComponent('W'.repeat(64))+'&suffix='+encodeURIComponent('W'.repeat(64))+'&size=160',
                'W'.repeat(64)+' -123 / 110 '+'W'.repeat(64),'rgb(255, 255, 255)',null);
    await check('/webcam?label=1&prefix=','-123 / 110','rgb(255, 255, 255)',52);
    assert.deepEqual(exceptions,[]);
    console.log('Verified transparent PNG pixels, unclipped text and customized styles in a real browser.');
  }finally{
    if(socket)socket.close();
    if(proc&&proc.exitCode===null){proc.kill();await Promise.race([new Promise(r=>proc.once('exit',r)),delay(2000)]);}
    // Chromium may leave Windows child processes holding profile files briefly.
    // The test runner's temporary directory is discarded after the job.
    try{fs.rmSync(dir,{recursive:true,force:true,maxRetries:3,retryDelay:200});}catch{}
    server.closeAllConnections();
    await new Promise(resolve=>server.close(resolve));
  }
});
