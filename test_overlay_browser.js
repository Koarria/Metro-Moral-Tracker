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
