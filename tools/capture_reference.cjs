// Optional review tool: Node.js + a local Chromium browser; no npm package.
const {spawn}=require('child_process'); const fs=require('fs');
const path=require('path');
const output=path.resolve(process.argv[2] || 'build/vector-v3-review');
fs.mkdirSync(output,{recursive:true});
(async()=>{
 const p=spawn(process.env.MESHCORE_BROWSER || 'chromium',['--headless','--no-sandbox','--disable-gpu','--no-first-run','--disable-background-networking','--user-data-dir='+fs.mkdtempSync('/tmp/meshcore-reference-'),'--remote-debugging-pipe'],{stdio:['ignore','ignore','ignore','pipe','pipe']});
 const deadline=setTimeout(()=>{p.kill();process.exitCode=1;},30000);
 p.on('exit',()=>clearTimeout(deadline));
 p.stdio[3].on('error',()=>{p.kill();process.exitCode=1;});
 p.stdio[4].on('error',()=>{p.kill();process.exitCode=1;});
 let seq=0,buf='',pending=new Map();p.stdio[4].on('data',b=>{buf+=b.toString();let pos;while((pos=buf.indexOf('\0'))>=0){let m=JSON.parse(buf.slice(0,pos));buf=buf.slice(pos+1);if(pending.has(m.id)){pending.get(m.id)(m);pending.delete(m.id)}}});
 function cmd(method,params={},sessionId){return new Promise(resolve=>{let id=++seq;pending.set(id,resolve);p.stdio[3].write(JSON.stringify({id,method,params,sessionId})+'\0')})}
 const {result:{targetId}}=await cmd('Target.createTarget',{url:'about:blank'});const {result:{sessionId:s}}=await cmd('Target.attachToTarget',{targetId,flatten:true});
 await cmd('Page.enable',{},s);await cmd('DOM.enable',{},s);await cmd('CSS.enable',{},s);
 await cmd('Emulation.setDeviceMetricsOverride',{width:1280,height:720,deviceScaleFactor:1,mobile:false},s);
 await cmd('Page.navigate',{url:'file://'+process.cwd()+'/assets/reference/meshcore_tab5_vector_dots_mockup.html'},s);
 await new Promise(r=>setTimeout(r,1300));
 await cmd('Runtime.evaluate',{expression:`let style=document.createElement('style');style.textContent='body{padding:0;min-height:720px}.container{width:1280px;max-width:none}.panel{width:1280px;height:720px;aspect-ratio:auto}.controls{display:none}';document.head.append(style);window.dispatchEvent(new Event('resize'));`,returnByValue:true},s);
 await new Promise(r=>setTimeout(r,1400));
 let metrics=await cmd('Runtime.evaluate',{expression:`JSON.stringify([...document.querySelectorAll('.topbar,.rail,.workspace,.eyebrow,.typed-wrap,.headline,.hero-title,.signal,.description,.cards,.metric,.bottom-grid,.module,.bottomline')].map(e=>({selector:e.className,rect:e.getBoundingClientRect().toJSON(),font:getComputedStyle(e).font,letterSpacing:getComputedStyle(e).letterSpacing})))`,returnByValue:true},s);
 let doc=await cmd('DOM.getDocument',{},s);let fonts={};for(let selector of ['.hero-title','.brand-name','.typed-wrap','.metric .num','.metric .label']){let q=await cmd('DOM.querySelector',{nodeId:doc.result.root.nodeId,selector},s);fonts[selector]=await cmd('CSS.getPlatformFontsForNode',{nodeId:q.result.nodeId},s)}
 fs.writeFileSync(path.join(output,'browser-metrics.json'),JSON.stringify({metrics:JSON.parse(metrics.result.result.value),fonts},null,2));
 const shot=await cmd('Page.captureScreenshot',{format:'png'},s);fs.writeFileSync(path.join(output,'reference.png'),Buffer.from(shot.result.data,'base64'));await cmd('Browser.close');
})().catch(e=>{console.error(e);process.exit(1)});
