// SPDX-License-Identifier: MPL-2.0
const fs=require('node:fs');
const {execFileSync}=require('node:child_process');
const assert=require('node:assert/strict');
const html=fs.readFileSync('preview/Bimmer-Diesel.html','utf8');
const encoded=html.match(/const module64 = "([^"]+)";/)[1];
const bytes=Buffer.from(encoded,'base64');
assert(bytes.equals(fs.readFileSync('build/preview.wasm')));
const modulePreview=new WebAssembly.Module(bytes);
assert.deepEqual(WebAssembly.Module.imports(modulePreview),[]);
const app=new WebAssembly.Instance(modulePreview).exports;
const native=execFileSync('build/frames',{maxBuffer:80*1024*1024});
const size=1280*480*4;
let offset=256*256*4;
let maxDiff=0;
for(let en=0;en<=1;++en) for(let six=0;six<=1;++six){
    app.init(0xbd010014|en|(six<<1));
    for(let page=0;page<7;++page){
        app.go(page);
        if(page===3) for(let t=0;t<8500;t+=100) app.paint(t);
        const ptr=app.paint(8500);
        const pixels=new Uint8Array(app.memory.buffer,ptr,size);
        for(let i=0;i<size;i+=4){
            for(let channel=0;channel<3;channel++){
                const delta=Math.abs(pixels[i+channel]-native[offset+i+2-channel]);
                maxDiff=Math.max(maxDiff,delta);
            }
            assert.equal(pixels[i+3],255);
        }
        offset+=size;
    }
}
assert.equal(offset,native.length);
// Different hosts can fuse FP multiply-add. Allow 2 intensity levels.
assert.ok(maxDiff<=2,'native / preview pixel discrepancy '+maxDiff);
app.init(0);
assert.equal(app.page(),1);
assert.ok(app.prefs()&2);
app.configure(1);
assert.equal(app.prefs()&2,0);
app.navigate(10,1200,454);
assert.equal(app.page(),6);
app.navigate(7,0,0);
assert.ok(app.prefs()&1);
app.navigate(4,0,0);
app.navigate(6,0,0);
assert.ok(app.prefs()&2);
app.navigate(8,0,0);
assert.equal(app.page(),1);
app.configure(4);
assert.equal(app.demo(),0);
const p=app.paint(5300),offline=Buffer.from(new Uint8Array(app.memory.buffer,p,size));
app.configure(4);
assert.equal(app.demo(),1);
const p2=app.paint(5300);
assert.ok(!offline.equals(new Uint8Array(app.memory.buffer,p2,size)));
console.log('PASS   28 native / WASM comparisons, max channel difference '+maxDiff+', offline and input controls');


app.go(3);
app.navigate(3,0,0);
assert.equal(app.info(),1);
const ordinary=app.prefs();
app.navigate(2,0,0);
assert.notEqual(ordinary,app.prefs());
app.navigate(8,0,0);
assert.equal(app.info(),0);
app.scenario(1,0);
for(let t=0;t<3100;t+=33) app.paint(t);
assert.equal(app.verdict(),6);
app.scenario(0,0);app.go(4);
const drive=Buffer.from(new Uint8Array(app.memory.buffer,app.paint(3300),size));
app.scenario(0,1);
assert.ok(!drive.equals(new Uint8Array(app.memory.buffer,app.paint(3300),size)));
console.log("PASS   preview reference control, deviation sample and Park");
