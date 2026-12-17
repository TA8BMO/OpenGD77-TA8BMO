const fs=require('fs'),assert=require('node:assert/strict');
const model=fs.readFileSync('model.js','utf8'),app=fs.readFileSync('app.js','utf8'),file=fs.readFileSync('codeplug.js','utf8');
// the D-STAR repeater record's own code, without the rest of codeplug.js (its readCodeplug() etc. would hide the ones below)
const rpt=file.slice(file.indexOf('const DSTAR_RPT ='),file.indexOf('const DSTAR_RPT_PIECE'))+file.slice(file.indexOf('function crc16Ccitt'),file.indexOf('function codeplugWriteMap'));
const {Codeplug,chSlotAddr,modeMismatch,writeAndVerify}=new Function('const CODEPLUG_SIZE=131072;'+rpt+model+'\n'+app.slice(app.indexOf('function modeMismatch'),app.indexOf('function supportsChannelModes'))+';return {Codeplug,chSlotAddr,modeMismatch,writeAndVerify}')();
const cp=new Codeplug(new Uint8Array(131072));
const settings=[{},{},{tg:286,nac:659,trunk:1},{dgid:45},{tg:37,id:4096,ran:44,correction:-19},{can:15,target:4},{reflector:321,reflectorType:2,reflectorModule:8,module:4,target:3}];
for(let i=0;i<1024;i++){
 const c=cp.addChannel(),mode=i%7;
 Object.assign(c,{mode,modeSettings:settings[mode],digital:mode>0,rxOnly:mode===6,wide:false});
}
const img=cp.toImage();assert.equal(modeMismatch(cp,img),0);
assert.deepEqual(new Codeplug(img).toImage(),img);
assert.equal(new Codeplug(img).dstarRpt,null);
{const d=new Codeplug(img);d.dstarRpt={mode:2,call:'BI4SVJ'};d.settingsDirty=true;const e=d.toImage();assert.deepEqual(new Codeplug(e).dstarRpt,{mode:2,call:'BI4SVJ'});e[0x6125]^=1;assert.equal(new Codeplug(e).dstarRpt,null);}
for(const n of [3,4,5,6,7,129,256,512,1024]){
 const at=chSlotAddr(n),bad=img.slice();bad[at+42]=0;bad[at+24]=cp.channels.get(n).mode===1?0:1;
 assert.equal(modeMismatch(cp,bad),n);
}
global.cps={};global.writeCodeplug=async()=>0;global.progressTo=()=>0;global.compareForVerify=()=>[];global.t=(key,{n})=>key+n;global.verifyVfos=async()=>[]; // the VFO read-back is tested with the Web CPS itself
(async()=>{global.readCodeplug=async()=>img;assert.deepEqual(await writeAndVerify(null,img,cp),[]);
const bad=img.slice();bad[chSlotAddr(4)+52]^=1;global.readCodeplug=async()=>bad;await assert.rejects(writeAndVerify(null,img,cp),/modeMismatch4/);
console.log(JSON.stringify(Array.from({length:7},(_,i)=>Array.from(img.slice(chSlotAddr(i+1),chSlotAddr(i+1)+56)))));
})();
