const fs=require('fs'),vm=require('vm'),assert=require('assert');
const ctx=vm.createContext({console,assert});
const src='const AREA={FLASH:1,EEPROM:2};'+fs.readFileSync(process.argv[2]+'/codeplug.js','utf8')+fs.readFileSync(process.argv[2]+'/model.js','utf8');
vm.runInContext(src+`
 const cp=new Codeplug(new Uint8Array(CODEPLUG_SIZE));
 const a=cp.addChannel(), b=cp.addChannel();
 const old=cp.ensureChannelContact(286,0,0);
 a.contact=old.number;b.contact=old.number;a.dirty=b.dirty=true;
 const list=cp.addTgList(); list.contacts=[old.number]; list.dirty=true; a.tgList=b.tgList=list.number;
 a.contact=cp.ensureChannelContact(91,0,a.contact).number;
 const loaded=new Codeplug(cp.toImage());
 assert.equal(loaded.contacts.get(loaded.channels.get(a.number).contact).id,91);
 assert.equal(loaded.contacts.get(loaded.channels.get(b.number).contact).id,286);
 assert.equal(loaded.channels.get(a.number).tgList,list.number);
 assert.deepEqual(loaded.tgLists.get(list.number).contacts,[old.number]);
 assert.equal(cp.ensureChannelContact(91,0,0).number,a.contact);
 assert.equal(cp.ensureChannelContact(91,1,0).callType,1);
 assert.equal(cp.ensureChannelContact(0,0,0),null);
 console.log('PASS: separate TG, group list, reuse, call type and codeplug reload');
`,ctx);




