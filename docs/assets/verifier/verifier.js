/* The page behind docs/verify.html. The reading itself happens in worker.js, which is built from
   wauvio/core/watermark.hpp by tools/verifier/build.sh. */
{
const HERE=document.currentScript.src,BASE=HERE.replace(/[^/]*$/,''),QUERY=(HERE.match(/\?.*/)||[''])[0];
const $=i=>document.getElementById('v-'+i),MAXS=480;
let known=[],audio=null,label,busy=[],run=0,last=null;
try{known=JSON.parse(localStorage.getItem('wauvio-known')||'[]').filter(k=>/^[0-9a-f]{16}$/.test(k.payload)&&k.flags>=0&&k.flags<16)}catch{}
const keep=()=>{try{localStorage.setItem('wauvio-known',JSON.stringify(known))}catch{}};
const el=(t,c,x)=>{const e=document.createElement(t);if(c)e.className=c;if(x!=null)e.textContent=x;return e};
const say=(cls,head,why)=>{$('verdict').className=cls;$('verdict').lastElementChild.textContent=head;$('why').textContent=why};
const progress=p=>{$('prog').hidden=p==null;$('prog').firstElementChild.style.width=(p||0)*100+'%'};
function key(){const t=$('wkey').value.trim();$('keymsg').textContent='';if(!t)return null;try{const v=BigInt(t);if(v<0n||v>0xffffffffffffffffn)throw 0;return v.toString()}catch{$('keymsg').textContent='That isn’t a 64-bit number, so the default key was used.';return null}}
function draw(){$('wave').classList.toggle('has',!!audio);const c=$('wave'),r=Math.min(2,devicePixelRatio||1),W=c.clientWidth,H=c.clientHeight;c.width=W*r;c.height=H*r;const x=c.getContext('2d');x.scale(r,r);const n=Math.floor(W/6);x.fillStyle=getComputedStyle(c).color;
 for(let i=0;i<n;i++){let v;if(audio){const d=audio.pcm[0],a=Math.floor(i/n*d.length),b=Math.floor((i+1)/n*d.length),s=Math.max(1,(b-a)/300|0);v=0;for(let j=a;j<b;j+=s)v=Math.max(v,Math.abs(d[j]))}else v=.16+.5*Math.abs(Math.sin(i*.31)*Math.sin(i*.083+1));const h=Math.max(3,Math.min(1,v)*H*.94);x.fillRect(i*6,(H-h)/2,4,h)}}
const ro=new ResizeObserver(draw);ro.observe($('wave'));
function cancel(){run++;busy.forEach(w=>w.terminate());busy=[];progress(null);$('stop').hidden=true}
function ask(msg,transfer=[]){return new Promise((ok,no)=>{const w=new Worker(BASE + 'worker.js' + QUERY);busy.push(w);const end=()=>{w.terminate();busy=busy.filter(b=>b!=w)};w.onmessage=e=>{end();e.data.error?no(Error(e.data.error)):ok(e.data)};w.onerror=e=>{end();no(Error(e.message||'The verifier did not start'))};w.postMessage({known:known.map(({payload,flags})=>({payload,flags})),key:key(),...msg},transfer)})}
// Plain WAV is read exactly as it is; anything else goes through the browser's own decoder.
function wav(buf){const v=new DataView(buf),id=p=>String.fromCharCode(...new Uint8Array(buf,p,4));if(buf.byteLength<44||id(0)!='RIFF'||id(8)!='WAVE')return null;let p=12,f,d;while(p+8<=buf.byteLength){const t=id(p),n=v.getUint32(p+4,true);if(t=='fmt '&&n>=16)f={t:v.getUint16(p+8,true),c:v.getUint16(p+10,true),r:v.getUint32(p+12,true),b:v.getUint16(p+22,true)};if(t=='data'){d=[p+8,Math.min(n,buf.byteLength-p-8)];if(f)break}p+=8+n+(n&1)}
 if(!f||!d||!f.c||f.r<8000)return null;const B=f.b/8,get=f.t==1&&f.b==16?o=>v.getInt16(o,true)/32768:f.t==1&&f.b==24?o=>(v.getInt16(o+1,true)*256+v.getUint8(o))/8388608:f.t==3&&f.b==32?o=>v.getFloat32(o,true):null;if(!get)return null;
 const all=Math.floor(d[1]/B/f.c),n=Math.min(all,f.r*MAXS),pcm=Array.from({length:Math.min(2,f.c)},()=>new Float32Array(n));pcm.forEach((a,c)=>{for(let i=0;i<n;i++)a[i]=get(d[0]+(i*f.c+c)*B)});return{pcm,rate:f.r,cut:all>n}}
async function decode(buf){const w=wav(buf);if(w)return w;const C=window.OfflineAudioContext||window.webkitOfflineAudioContext,a=await new Promise((ok,no)=>{const p=new C(2,1,44100).decodeAudioData(buf.slice(0),ok,no);p?.catch?.(no)}),n=Math.min(a.length,a.sampleRate*MAXS);return{pcm:Array.from({length:Math.min(2,a.numberOfChannels)},(_,c)=>a.getChannelData(c).slice(0,n)),rate:a.sampleRate,cut:a.length>n}}
async function open(name,get){cancel();const my=run;audio=null;label=null;last=null;draw();$('marks').replaceChildren();$('more').hidden=true;$('name').textContent=name;say('','Reading the file…','');
 let buf;try{buf=await get();const a=await decode(buf);if(my!=run)return;audio=a}catch{if(my==run)say('part','This file couldn’t be opened','Your browser can’t decode it. Try a WAV or MP3 version.');return}
 if(audio.pcm[0].length<audio.rate){audio=null;say('part','That clip is too short','Use at least a few seconds. Around 15 seconds or more works best.');return}
 const sec=Math.round(audio.pcm[0].length/audio.rate);$('name').textContent=`${name} · ${Math.floor(sec/60)}:${String(sec%60).padStart(2,'0')}${audio.cut?' (first 8 minutes)':''}`;draw();check(buf)}
async function check(buf){if(!audio)return;cancel();const my=run;$('marks').replaceChildren();$('more').hidden=true;say('','Listening for the mark…','');
 try{const isWav=buf&&new DataView(buf).getUint32(0)==0x52494646,r=await ask({pcm:audio.pcm,rate:audio.rate,mode:0,file:isWav?buf:null});if(my!=run)return;if(buf)label=r.label;show(r.result,false)}catch(e){if(my==run)say('part','The check didn’t finish',location.protocol==='file:'?'Browsers don’t allow this from a local file. Open the page through a web server or the online documentation.':e.message+'. Reload the page and try again.')}}
async function search(mode){if(!audio)return;cancel();const my=run,L=audio.rate*15,n=audio.pcm[0].length,parts=n<=L?1:Math.min(4,Math.max(1,Math.floor(n/L))),jobs=Array.from({length:parts},(_,i)=>i);let done=0,best=null;$('marks').replaceChildren();$('more').hidden=false;$('search').hidden=$('deep').hidden=true;$('stop').hidden=false;progress(.03);
 say('','Trying other speeds…',mode==2?'This can take several minutes. Keep the page open.':'This can take a minute or two on a phone.');
 const one=async()=>{while(jobs.length&&my==run&&!best){const i=jobs.shift(),s=Math.floor((i+.5)/parts*Math.max(0,n-L)),r=(await ask({pcm:audio.pcm.map(c=>c.slice(s,s+L)),rate:audio.rate,mode})).result;if(my!=run)return;progress(++done/parts);if(r.marks.length&&!best){best=r;cancel();show(r,true)}}};
 try{await Promise.all(Array.from({length:Math.min(parts,Math.max(1,(navigator.hardwareConcurrency||2)-1),4)},()=>one().catch(e=>{if(my==run)throw e})));if(my==run&&!best){cancel();show(last?{...last,marks:[]}:{marks:[]},true)}}catch(e){if(my==run){cancel();say('part','The search didn’t finish',e.message);buttons()}}}
function buttons(){$('more').hidden=false;$('search').hidden=$('deep').hidden=false;$('stop').hidden=true}
const none=s=>!s||/^none$/i.test(s);
function card(m){const d=el('div','vmark'),k=known.find(k=>k.payload==m.payload&&k.flags==m.flags),dl=el('dl');const add=(t,v,b)=>{const g=el('div');g.append(el('dt','',t),el('dd',b?'big':'',v));dl.append(g)};
 if(k)add('Known track',k.name,1);add('Track ID',m.id=='0'?'Not set':m.id,!k);add('Wauvio version',m.version);add('Made with',{'Wauvio-COMPOSE':'Wauvio Compose','Wauvio-USER+COMPOSE':'Wauvio and Compose'}[m.origin]||'Wauvio');if(!none(m.parts))add('Contains',m.parts.replace(/VOCAL/,'vocals').replace(/SFX/,'sound effects').replace(/\bFX\b/,'effects'));if(!none(m.singers))add('Singers',m.singers);d.append(dl);
 if(!k){const f=el('form','vsave'),i=el('input'),b=el('button','vbtn l','Save as known track');i.type='text';i.placeholder='Track name';i.setAttribute('aria-label','Track name');i.value=$('name').textContent.split(' · ')[0].replace(/\.\w{2,4}$/,'');f.append(i,b);f.onsubmit=e=>{e.preventDefault();known.push({payload:m.payload,flags:m.flags,name:i.value.trim()||'Track '+m.id});keep();list();d.replaceWith(card(m))};d.append(f)}
 const c=el('p','vmuted','Mark: ');c.append(el('code','',m.payload+' '+m.flags));d.append(c);return d}
function show(r,searched){last=r;progress(null);$('marks').replaceChildren(...r.marks.map(card));$('more').hidden=true;
 const pc=v=>'about '+Math.round(v*100)+'%',sp=r.speed||1,pi=r.pitch||1,ch=Math.abs(sp-1)>.002||Math.abs(pi-1)>.002,how=!ch?'':Math.abs(sp-pi)<.004?` It’s playing at ${pc(sp)} of its original speed.`:Math.abs(pi-1)<.004?` Its tempo is ${pc(sp)} of the original, at the same pitch.`:` Its tempo is ${pc(sp)} and its pitch ${pc(pi)} of the original.`;
 const tag=label?(r.marks.length?(r.marks.some(m=>m.id==label.id&&m.version==label.version)?' The label inside the file agrees.':` The label inside the file says something different: track ID ${label.id}, Wauvio ${label.version}.`):` The file has a Wauvio ${label.version} label with track ID ${label.id}, but a label is easy to copy or fake.`):'';
 if(r.marks.length)say('yes',r.marks.length>1?`Yes, with ${r.marks.length} marks`:'Yes, this is Wauvio audio',(r.marks.length>1?'It was marked more than once, so parts of it may come from different exports.':'The hidden mark was read from the sound itself.')+how+tag);
 else if(r.ambiguous){say('part','Not sure which track','Two known tracks fit equally well. A longer or cleaner clip should settle it.'+tag);buttons()}
 else if(r.detected){say('part','Probably Wauvio audio','The mark’s pattern is there, but its ID can’t be read. Try a longer clip, or add the track to your list below.'+tag);buttons()}
 else{say('no','No Wauvio mark found',(searched?'Other speeds didn’t turn one up either.':'If the audio was sped up, slowed down or pitch-shifted, search for that next.')+tag);buttons()}}
function list(){$('list').replaceChildren(...known.map((k,i)=>{const l=el('li'),s=el('span','',k.name),b=el('button','','Remove');b.setAttribute('aria-label','Remove '+k.name);b.onclick=()=>{known.splice(i,1);keep();list()};l.append(s,b);return l}));if(!known.length)$('list').append(el('li','vmuted','No tracks yet.'))}
$('pick').onclick=()=>$('file').click();$('file').onchange=e=>{const f=e.target.files[0];if(f)open(f.name,()=>f.arrayBuffer());e.target.value=''};
$('sample').onclick=()=>open('Sample song.mp3',()=>fetch(BASE + 'sample.mp3').then(r=>{if(!r.ok)throw 0;return r.arrayBuffer()}));
for(const t of['dragover','dragenter'])addEventListener(t,e=>{e.preventDefault();$('drop').classList.add('over')});for(const t of['dragleave','drop'])addEventListener(t,e=>{e.preventDefault();$('drop').classList.remove('over')});
addEventListener('drop',e=>{const f=e.dataTransfer?.files[0];if(f)open(f.name,()=>f.arrayBuffer())});
$('search').onclick=()=>search(1);$('deep').onclick=()=>search(2);$('stop').onclick=()=>{cancel();say('','Search stopped','');buttons()};
$('wkey').onchange=()=>{key();if(audio)check()};
$('add').onclick=()=>{let ok=0,bad=0;for(const t of $('paste').value.split('\n')){if(!t.trim())continue;const m=t.trim().match(/^(?:0x)?([0-9a-f]{16})\s+(\d+)(?:\s+(.*))?$/i);if(!m||+m[2]>15){bad++;continue}const p=m[1].toLowerCase();if(!known.some(k=>k.payload==p&&k.flags==+m[2])){known.push({payload:p,flags:+m[2],name:m[3]||p});ok++}}keep();list();$('addmsg').textContent=`Added ${ok}.`+(bad?` Couldn’t read ${bad} line${bad>1?'s':''}.`:'');if(ok&&audio&&!last?.marks?.length)check()};
$('copy').onclick=()=>navigator.clipboard.writeText(known.map(k=>`${k.payload} ${k.flags} ${k.name}`).join('\n')).then(()=>$('addmsg').textContent='Copied.',()=>$('addmsg').textContent='Copying was blocked by the browser.');
list();draw();
}
