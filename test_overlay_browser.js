'use strict';
const assert = require('node:assert/strict');
const test = require('node:test');
const {SpoilerVisibility} = require('./overlay.js');

test('default hidden, manual show resets at chapter change',()=>{
  const v=new SpoilerVisibility();
  assert.equal(v.update(true,'l00_1'),false);
  assert.equal(v.toggle(),true);
  assert.equal(v.update(true,'l00_1'),true);
  assert.equal(v.update(true,'l00_2'),false);
});
test('show mode opens next chapter and permits temporary hiding',()=>{
  const v=new SpoilerVisibility();
  v.update(true,'l00_1');
  assert.equal(v.setDefault(true),true);
  assert.equal(v.toggle(),false);
  assert.equal(v.update(true,'l00_1'),false);
  assert.equal(v.update(true,'l00_2'),true);
  assert.equal(v.setDefault(false),false);
});
test('unavailable hides immediately, same chapter retains override',()=>{
  const v=new SpoilerVisibility();
  v.update(true,'l00_1');
  v.toggle();
  assert.equal(v.update(false,null),false);
  assert.equal(v.toggle(),false);
  assert.equal(v.update(true,'l00_1'),true);
  assert.equal(v.update(true,'l00_2'),false);
});
test('new page always defaults to hidden',()=>{
  const v=new SpoilerVisibility();
  v.setDefault(true);
  assert.equal(v.update(true,'l00_1'),true);
  const fresh=new SpoilerVisibility();
  assert.equal(fresh.update(true,'l00_1'),false);
});

test('browser DOM updates score, marks tasks, hides on chapter change and request failure', async () => {
  const vm = require('node:vm');
  const fs = require('node:fs');
  class Element {
    constructor() { this.children=[]; this.listeners={}; this.attributes={}; this.textContent=''; }
    addEventListener(name, fn) { this.listeners[name]=fn; }
    setAttribute(name, val) { this.attributes[name]=val; }
    append(...items) { this.children.push(...items); }
    replaceChildren(...items) { this.children=items; }
  }
  const elements=new Map();
  const el=id=>{if(!elements.has(id))elements.set(id,new Element());return elements.get(id);};
  const document={getElementById:el,createDocumentFragment:()=>new Element(),createElement:()=>new Element()};
  const sample=(chapter,score,status)=>({
    available:true, chapter_id:chapter, chapter:chapter, score, threshold:110,
    positive:score, negative:0, message:'Live verbunden', ending:'Test',
    chapter_points:{positive:score,maximum:5,negative:0,net:score},
    forecast:{status:'possible',text:'Möglich',remaining_upper:100,missing:110-score,final_upper:100+score},
    tasks:[{title:'+1',hint:'Gitarre',status,uncertainty:''}],
    task_summary:{positive_done:status==='done'?1:0,positive_total:1,negative_done:0},
    note:''
  });
  let next=sample('Sparta',0,'open');
  let poll;
  vm.runInNewContext(fs.readFileSync(require.resolve('./overlay.js'),'utf8'),{
    document, AbortController, setTimeout, clearTimeout,
    setInterval:fn=>{poll=fn;},
    fetch:async()=>{if(!next)throw new Error('offline');return {ok:true,json:async()=>next};}
  });
  await new Promise(resolve=>setImmediate(resolve));
  assert.equal(el('score').textContent,'0');
  assert.equal(el('spoilers').hidden,true);
  el('spoilerButton').listeners.click();
  assert.equal(el('spoilers').hidden,false);
  assert.equal(el('tasks').children[0].children[0].className,'task open');
  next=sample('Sparta',1,'done'); await poll();
  assert.equal(el('score').textContent,'1');
  assert.equal(el('tasks').children[0].children[0].className,'task done');
  next=sample('Ashes',1,'open'); await poll();
  assert.equal(el('spoilers').hidden,true);
  assert.equal(el('tasks').children.length,0);
  el('spoilerMode').listeners.change({target:{value:'show'}});
  assert.equal(el('spoilers').hidden,false);
  next=null; await poll();
  assert.equal(el('score').textContent,'—');
  assert.equal(el('spoilers').hidden,true);
  assert.equal(el('spoilerButton').disabled,true);
});

const {parseStyle, counterText} = require('./webcam.js');

test('webcam URL customizes and validates color, size, label and outline', () => {
  assert.deepEqual(parseStyle(''),{color:'#ffffff',size:52,label:false,outline:true,prefix:'',suffix:''});
  assert.deepEqual(parseStyle('?color=ABCDEF&size=72&label=1&outline=0'),
                   {color:'#abcdef',size:72,label:true,outline:false,prefix:'',suffix:''});
  assert.equal(parseStyle('?color=%23ff0099').color,'#ff0099');
  for(const color of ['red','123','ffffff;display:none','url(http://test)']) {
    assert.equal(parseStyle('?color='+encodeURIComponent(color)).color,'#ffffff');
  }
  for(const size of ['0','15','161','1000','72px','Infinity','-5','1e2']) {
    assert.equal(parseStyle('?size='+encodeURIComponent(size)).size,52);
  }
  assert.equal(parseStyle('?size=16').size,16);
  assert.equal(parseStyle('?size=160').size,160);
});

test('webcam suffix supports Unicode, literal text and independent URLs', () => {
  const snapshot = {available:true,score:42,threshold:110};
  const parse = text => parseStyle('?suffix='+encodeURIComponent(text));
  assert.equal(parse('  für\n das gute Ende  & + # ? / <b> 🎉  ').suffix,
               'für das gute Ende & + # ? / <b> 🎉');
  assert.equal(parse('🎉'.repeat(65)).suffix,'🎉'.repeat(64));
  assert.equal(parse('a'.repeat(63)+' bc').suffix,'a'.repeat(63));
  assert.equal(parse('\u0000\t  ').suffix,'');
  assert.equal(parse('text&label=1').label,false);
  assert.equal(counterText(snapshot,parse('für das gute Ende')),'42 / 110 für das gute Ende');
  const label = parseStyle('?label=1&suffix=Good+Ending');
  assert.equal(counterText(snapshot,label),'Erhalten 42 / 110 Good Ending');
  assert.equal(counterText({available:true,score:-5,threshold:110},label),'Erhalten -5 / 110 Good Ending');
  assert.equal(counterText(null,label),'Erhalten — / 110 Good Ending');
  assert.equal(counterText(snapshot,parse('<img src=x onerror=alert(1)>')),'42 / 110 <img src=x onerror=alert(1)>');
  assert.equal(counterText(snapshot,parse('')),'42 / 110');
  assert.equal(counterText(snapshot,parseStyle('')),'42 / 110');
});

test('custom prefix and suffix are independent, literal, bounded and compatible with old URLs', () => {
  const snapshot = {available:true,score:42,threshold:110};
  const parse = (prefix,suffix) => parseStyle('?'+new URLSearchParams({prefix,suffix}));
  assert.equal(counterText(snapshot,parse('Goal:','points')),'Goal: 42 / 110 points');
  assert.equal(counterText(snapshot,parse('Erhalten:','')),'Erhalten: 42 / 110');
  assert.equal(counterText(snapshot,parse('','Good Ending')),'42 / 110 Good Ending');
  assert.equal(counterText(snapshot,parse('','')),'42 / 110');
  assert.equal(counterText(null,parse('Ziel:','Punkte')),'Ziel: — / 110 Punkte');
  assert.equal(counterText(snapshot,parse('  Ä & <b> 🎉  ','  für\n das Ende ')),
               'Ä & <b> 🎉 42 / 110 für das Ende');
  assert.equal(parse('🎉'.repeat(65),'W'.repeat(65)).prefix,'🎉'.repeat(64));
  assert.equal(parse('🎉'.repeat(65),'W'.repeat(65)).suffix,'W'.repeat(64));
  assert.equal(counterText(snapshot,parseStyle('?label=1&prefix=Custom')),'Custom 42 / 110');
  assert.equal(counterText(snapshot,parseStyle('?label=1&prefix=')),'42 / 110');
  assert.equal(counterText(snapshot,parseStyle('?label=1')),'Erhalten 42 / 110');
});

test('webcam follows the net total, handles zero, negative, over-goal and unavailable scores', () => {
  const style = parseStyle('');
  assert.equal(counterText(null,style),'— / 110');
  assert.equal(counterText({available:false,score:42,threshold:110},style),'— / 110');
  assert.equal(counterText({available:true,score:null,threshold:110},style),'— / 110');
  for(const score of [0,42,-5,110,147]) {
    const snapshot={available:true,score,positive:190,threshold:110};
    assert.equal(counterText(snapshot,style),score+' / 110');
    assert.equal(counterText(snapshot,parseStyle('?label=1')),'Erhalten '+score+' / 110');
  }
});

test('webcam page updates live, has no chapter spoilers, and clears stale values', async () => {
  const vm=require('node:vm');
  const fs=require('node:fs');
  const styleVars={};
  const classes=new Set();
  const element={textContent:'',classList:{add:name=>classes.add(name)}};
  let poll,next={available:true,score:29,threshold:110};
  vm.runInNewContext(fs.readFileSync(require.resolve('./webcam.js'),'utf8'), {
    window:{location:{search:'?color=00ff00&size=64&label=1&outline=0'}},
    document:{
      documentElement:{style:{setProperty:(name,value)=>styleVars[name]=value}},
      getElementById:id=>{assert.equal(id,'counter');return element;}
    },
    URLSearchParams,AbortController,setTimeout,clearTimeout,
    setInterval:fn=>{poll=fn;},
    fetch:async(path)=>{assert.equal(path,'/counter-state');if(next===null)throw new Error('offline');return {ok:true,json:async()=>next};}
  });
  await new Promise(resolve=>setImmediate(resolve));
  assert.equal(element.textContent,'Erhalten 29 / 110');
  assert.deepEqual(styleVars,{'--counter-color':'#00ff00','--counter-size':'64px'});
  assert.equal(classes.has('outline'),false);
  assert.equal(classes.has('with-label'),true);
  next={available:true,score:28,threshold:110};await poll();
  assert.equal(element.textContent,'Erhalten 28 / 110');
  next=null;await poll();
  assert.equal(element.textContent,'Erhalten — / 110');
});
