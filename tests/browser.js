// SPDX-License-Identifier: MPL-2.0
const fs = require('node:fs');
const vm = require('node:vm');
const assert = require('node:assert/strict');
const html = fs.readFileSync('preview/Bimmer-Diesel.html','utf8');
const source = html.match(/<script>([\s\S]*)<\/script>/)[1];
let key, drawCount=0, t=0, raf;
let cached={};
class ImageData {
    constructor(data,w,h) {
        this.data=data;
        assert.equal(data.byteLength,1280*480*4);
        assert.equal(w,1280);
        assert.equal(h,480);
    }
}
const target = {putImageData(image,x,y) {
    ++drawCount;
    assert.equal(image.data[3],255);
    assert.equal(x+y,0);
}};
function control() {
    return {children:[], attributes:{}, hidden:false, textContent:'',
        appendChild(el){this.children.push(el);}, setAttribute(k,v){this.attributes[k]=v;},
        getContext(){return target;},getBoundingClientRect(){return {left:0,top:0,width:1280,height:480};},
        focus(){} };
}
const els=Object.fromEntries(Array.from(html.matchAll(/\bid="([^"]+)"/g),m=>[m[1],control()]));
const document={hidden:false,documentElement:{},getElementById(id){assert.ok(els[id],id);return els[id];},
    createElement:()=>control(),addEventListener(type,cb){assert.equal(type,"keydown");key=cb;}};
async function run(){
    await vm.runInNewContext(source,{atob,ImageData,document,WebAssembly,
        performance:{now(){return t;}},requestAnimationFrame(fn){raf=fn;},
        localStorage:{getItem:k=>cached[k],setItem:(k,v)=>cached[k]=v}});
    assert.equal(els.problem.textContent,"");
    assert.equal(els.nav.children.length,8);
    function press(k){key({key:k,target:{tagName:"CANVAS"},preventDefault(){}});}
    function advance(n){for(let i=0;i<n;++i){t+=16.6667;raf(t);}}
    function read(){return els.screen.attributes['aria-label'];}
    function click(x,y){els.screen.onclick({clientX:x,clientY:y});}
    for(const lang of ["ro","en"]){
        if(lang==="en") els.lang.onclick();
        assert.equal(document.documentElement.lang,lang);
        for(const motor of ["b47","b57"]) {
            els[motor].onclick();
            for(let i=0;i<8;++i) {
                els.nav.children[i].onclick();
                assert.ok(read().includes(els.nav.children[i].textContent));
                assert.ok(read().includes(motor.toUpperCase()));
                assert.equal(els.park.hidden,i!==4 && i!==6);
                assert.equal(els.regen.hidden,i!==0);
                assert.equal(els.info.hidden,i===7);
                if (i===7) {
                    assert.equal(els.settings.children.filter(o=>!o.hidden).length,5);
                    press("Escape");continue;
                }
                els.info.onclick();assert.equal(els.info.attributes['aria-pressed'],"true");
                press('ArrowRight');press('ArrowLeft');press('Escape');
                assert.equal(els.info.attributes['aria-pressed'],"false");
                if(i===4) {els.park.onclick();advance(3);els.park.onclick();}
                if(i===6) {
                    els.park.onclick();
                    click(160,363);press('ArrowRight');press('Enter');
                    advance(4);
                    click(481,360);press('Escape');
                    click(773,355);press('ArrowRight');press('PageDown');press('ArrowDown');press('Enter');
                    click(1067,360);assert.equal(els.info.attributes['aria-pressed'],"true");
                    press('Escape');els.park.onclick();
                    assert.ok(read().includes(els.nav.children[6].textContent));
                }
                if(i===5) {click(1020,287);press('Escape');assert.ok(read().includes(els.nav.children[5].textContent));}
                els.example.onclick();advance(5);els.example.onclick();
                els.source.onclick();
                assert.ok(read().includes("Offline"));
                els.source.onclick();assert.ok(read().includes("Demo"));
                els.pause.onclick();
                let count=drawCount;advance(12);assert.equal(count,drawCount);
                els.pause.onclick();advance(5);assert.ok(drawCount>count);
            }
        }
    }
    els.nav.children[0].onclick();els.regen.onclick();assert.match(els.regen.textContent,/Normal/);
    els.regen.onclick();assert.match(els.regen.textContent,/Regen/);
    click(535,450);assert.match(read(),/Turbo/);
    const before=drawCount;advance(60);assert.ok(drawCount-before>=29 && drawCount-before<=31);
    assert.equal(els.problem.textContent,"");
    console.log("PASS   Offline HTML script, 32 navigation paths, touch, status, arrows, pause, offline, examples, Park, sources, regen, language, 60Hz input frames -> "+(drawCount-before)+" rendered");
}
run().catch(e=>{console.error(e);process.exit(1);});
