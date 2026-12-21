const $=id=>document.getElementById(id),canvas=$('game'),touch=matchMedia('(pointer:coarse)').matches||navigator.maxTouchPoints>0;
let lang=new URLSearchParams(location.search).get('lang')||navigator.language.slice(0,2),en=lang!=='ko';
let loaded=false,mode=0,paused=false,previous=0,began=false,muted=false,last=0,quality=1,context,until=0;
const l=(ko,eng)=>en?eng:ko;
const stations=()=>l(['금빛 다리','청록 시장','새벽 종탑','달빛 언덕','바람 정원','별빛 부두'],['Golden Bridge','Jade Market','Dawn Tower','Moon Hill','Wind Garden','Star Pier']);
const commands=[
 ['W A S D  /  Shift','이동 / 달리기','Move / Run'],['Space','점프 · 천 펼치기 / 접기 · 객차에서 뛰어내리기','Jump · Open or fold glider · Jump off car'],
 ['Q / E','비행 중 하강 / 상승','Descend / Ascend in flight'],['F / 1 – 6','승하차 / 내릴 역 선택','Board or exit / Choose stop'],
 ['T / B','도시 관람 / 풍등 배 관람','City tour / Lantern boats'],['R / Home','마지막 길 / 첫 다리로 복귀','Last road / First bridge'],
 ['H / Esc','조작 안내 / 메인 화면','Controls / Menu'],['P / M','일시 정지 / 소리 전환','Pause / Sound'],['F2 / F9','화질 전환 / 화면 저장','Change resolution / Save view']];
function localize(){
 document.documentElement.lang=en?'en':'ko';document.title='ÁMBAR · '+l('빛의 도시','City of Light');
 document.querySelectorAll('[data-ko]').forEach(e=>e.textContent=e.dataset[en?'en':'ko']);
 $('language').textContent=l('EN','한');$('language').title=l('English','한국어');
 $('back').title=l('메인 화면','Menu');$('fullscreen').title=l('전체 화면','Full screen');$('sound').title=l('소리 전환','Sound');$('sound').setAttribute('aria-pressed',!muted);
 if(began)$('start').firstElementChild.textContent=l('여행 계속','Continue');
 $('rows').replaceChildren();
 for(const [key,ko,eng] of [...commands,[l('오른쪽 드래그 / 휠','Right drag / Wheel'),'시점 회전 / 확대·축소','Orbit / Zoom']]){
  const row=document.createElement('div'),b=document.createElement('b');b.textContent=key;row.append(b,l(ko,eng));$('rows').append(row);
 }
 $('stops').replaceChildren();stations().forEach((name,i)=>{
  let b=document.createElement('button');b.textContent=(i+1)+(innerWidth>700?' '+name:'');b.title=name;b.onclick=()=>{Module._key(49+i,1);Module._key(49+i,0);b.blur()};$('stops').append(b);
 });
}
function resize(){
 const ratio=Math.min(devicePixelRatio,Math.sqrt(quality*2304000/Math.max(innerWidth*innerHeight,1)),4096/Math.max(innerWidth,innerHeight));
 canvas.width=Math.max(1,Math.round(innerWidth*ratio));canvas.height=Math.max(1,Math.round(innerHeight*ratio));
 localize();
}
window.addEventListener('resize',resize);resize();
function pump(){
 if(!context||!loaded||muted||document.hidden||context.state!=='running')return;
 const n=2048;
 until=Math.max(until,context.currentTime);
 while(until<context.currentTime+.125){
  const b=context.createBuffer(2,n,48000),p=Module._samples(n)>>>1,pcm=Module.HEAP16;
  for(let c=0;c<2;c++){let a=b.getChannelData(c);for(let i=0;i<n;i++)a[i]=pcm[p+i*2+c]/32768}
  let node=context.createBufferSource();node.buffer=b;node.connect(context.destination);node.start(until);until+=n/48000;
 }
}
function audio(){
 if(!window.AudioContext||muted||!loaded)return;
 if(!context){context=new AudioContext();setInterval(pump,28)}
 if(context.state==='suspended')context.resume().catch(()=>{});
}
function mute(){
 muted=!muted;$('sound').querySelector('use').setAttribute('href',muted?'#silent':'#volume');$('sound').setAttribute('aria-pressed',!muted);
 if(muted)context?.suspend();else audio();
}
const helpOpen=()=>$('guide').open;
function sync(){
 if(!loaded)return;
 Module._mode(mode,+(paused||helpOpen()||document.hidden));
 $('main').hidden=$('shade').hidden=mode!==0;$('back').hidden=mode===0;
 $('mobile').hidden=!touch||mode!==1||paused||helpOpen();$('language').hidden=mode!==0;
 $('pause').hidden=!paused||helpOpen();$('hud').hidden=true;
 $('pad').firstElementChild.style.transform='';
}
function go(m){
 if(!loaded)return;
 if(m>=2){if(mode<2)previous=mode;else if(mode===m)m=previous}
 if(m===1)began=true;
 mode=m;paused=false;sync();localize();audio();document.activeElement.blur();
}
function help(){if(helpOpen())$('guide').close();else $('guide').showModal();sync()}
$('guide').onclose=sync;$('close').onclick=help;$('help').onclick=help;
$('language').onclick=()=>{en=!en;localize();$('language').blur()};
$('start').onclick=()=>go(1);$('boats').onclick=()=>go(3);$('drone').onclick=()=>go(2);
$('sound').onclick=()=>{mute();$('sound').blur()};$('back').onclick=()=>go(0);
if(!document.fullscreenEnabled)$('fullscreen').hidden=true;
$('fullscreen').onclick=()=>{(document.fullscreenElement?document.exitFullscreen():document.documentElement.requestFullscreen()).catch(()=>{});$('fullscreen').blur()};
function save(){
 let a=document.createElement('a');a.download='Ambar-'+Date.now()+'.png';a.href=canvas.toDataURL('image/png');a.click()
}
let capture=false;
function keyboard(e){
 if(!loaded||e.metaKey||e.ctrlKey||e.altKey)return;
 const down=e.type==='keydown',k=e.code;
 if((k==='Enter'||k==='Space')&&e.target.tagName==='BUTTON')return;
 if(!/^(Key[WASDREQFHBPMT]|ShiftLeft|ShiftRight|Digit[1-6]|Space|Home|Escape|Enter|F2|F9)$/.test(k))return;
 e.preventDefault();if(e.repeat)return;
 if(down){
  if(helpOpen()){if(['Enter','Escape','KeyH'].includes(k))help();return}
  if(k==='KeyM')return mute();
  audio();
  if(k==='Escape')return go(0);
  if(k==='KeyH')return help();
  if(k==='KeyT')return go(2);
  if(k==='KeyB')return go(3);
  if(k==='F2'){quality=quality===1?.45:quality===.45?1.8:1;resize();return}
  if(k==='F9'){capture=true;return}
  if(!mode&&['Space','Enter'].includes(k))return go(1);
  if(mode&&k==='KeyP'){paused=!paused;sync();return}
 }
 if(mode!==1||paused||helpOpen())return;
 const code=k.startsWith('Shift')?16:k==='Home'?36:k==='Space'?32:k.at(-1).charCodeAt();
 Module._key(code,+down);
}
window.addEventListener('keydown',keyboard);window.addEventListener('keyup',keyboard);
window.addEventListener('blur',()=>{points.clear();sync()});
document.addEventListener('visibilitychange',()=>{last=0;sync();if(document.hidden)context?.suspend();else if(!muted&&context)audio()});
canvas.oncontextmenu=e=>e.preventDefault();
const points=new Map(),pinch=()=>{let [a,b]=points.values();return Math.hypot(a.x-b.x,a.y-b.y)};
canvas.onpointerdown=e=>{if(mode===1&&(e.button===2||e.pointerType!=='mouse')){points.set(e.pointerId,e);canvas.setPointerCapture(e.pointerId)}};
canvas.onpointermove=e=>{
 let p=points.get(e.pointerId);if(!p||mode!==1||paused||helpOpen())return;
 let d=points.size===2?pinch():0;points.set(e.pointerId,e);
 if(d)Module._camera(0,0,(d-pinch())*4);else Module._camera(e.x-p.x,e.y-p.y,0);
};
canvas.onlostpointercapture=e=>points.delete(e.pointerId);
canvas.onwheel=e=>{e.preventDefault();if(mode===1&&!paused&&!helpOpen())Module._camera(0,0,e.deltaY*(e.deltaMode?20:1))};
for(let b of $('buttons').children){
 b.onpointerdown=e=>{e.preventDefault();b.setPointerCapture(e.pointerId);Module._key(+b.dataset.key,1)};
 b.onlostpointercapture=()=>Module._key(+b.dataset.key,0);
}
let pad=$('pad');
function steer(e){
 if(!pad.hasPointerCapture(e.pointerId))return;
 let r=pad.getBoundingClientRect(),x=e.x-r.left-56,y=e.y-r.top-56,d=Math.hypot(x,y),s=Math.min(1,37/Math.max(d,1));
 pad.firstElementChild.style.transform='translate('+x*s+'px,'+y*s+'px)';
 [y< -10,y>10,x< -10,x>10,d>47].forEach((v,i)=>Module._key([87,83,65,68,16][i],+v));
}
pad.onpointerdown=e=>{pad.setPointerCapture(e.pointerId);steer(e)};pad.onpointermove=steer;
pad.onlostpointercapture=()=>{for(let k of [87,83,65,68,16])Module._key(k,0);pad.firstElementChild.style.transform=''};
window.indicate=(ground,fly,on,booked,wait,nearby,dist,clock)=>{
 if(!mode||paused||helpOpen())return;
 let title='',msg='',stopped=clock<3.5,sec=Math.ceil((stopped?3.5:10.5)-clock),names=stations();
 if(mode>=2){
  title=mode===2?l('도시 관람','City tour'):l('풍등 배 관람','Lantern boats');
  msg=touch?l('메뉴 버튼으로 돌아가기','Tap menu to return'):(mode===2?'T':'B')+l('  ·  돌아가기','  ·  Return');
 }else if(on>=0){
  title=(stopped?'':l('다음 역  ','Next  '))+names[stopped?on:(on+1)%6]+'   ·   '+sec+l(stopped?'초 후 출발':'초 후 도착',stopped?'s to departure':'s to arrival');
  msg=(booked>=0?l('하차 예약  ','Exit at  ')+names[booked]:l('F  하차','F  Exit'))+'   ·   '+l(touch?'점프  뛰어내리기':'Space  뛰어내리기',touch?'Jump off':'Space  Jump off');
 }else if(ground&&nearby>=0&&dist<17){
  title=names[nearby]+'   ·   '+l('순환 케이블카','Cable car loop');
  msg=dist>=5.25?l('청록색 승강장까지 ','Turquoise platform in ')+Math.ceil(dist)+' m':wait>=0?l('탑승 예약 완료  ·  F 취소','Waiting for car  ·  F Cancel'):stopped&&clock<3.28?l('F  탑승  ·  다음 역  ','F  Board  ·  Next  ')+names[(nearby+1)%6]:l('F  탑승 예약','F  Wait for next car');
 }
 if($('hud').hidden===!!title)$('hud').hidden=!title;
 if($('stop').textContent!==title)$('stop').textContent=title;
 if($('hint').textContent!==msg)$('hint').textContent=msg;
 $('stops').hidden=mode!==1||on<0;
 if(on>=0)Array.from($('stops').children).forEach((e,i)=>e.classList.toggle('chosen',i===booked));
 let jump=$('buttons').lastElementChild,label=fly?l('접기','Fold'):ground?l('점프','Jump'):l('비행','Glide');
 if(jump.textContent!==label)jump.textContent=label;
};
function tick(now){
 if(!document.hidden){
  Module._draw(last?Math.min(.1,(now-last)*.001):1/60);last=now;
  if(capture){capture=false;save()}
 }
 requestAnimationFrame(tick);
}
window.ready=()=>{loaded=true;$('loading').hidden=true;$('actions').hidden=false;sync();document.body.classList.add('loaded');requestAnimationFrame(tick)};
window.failed=()=>{loaded=false;$('main').hidden=$('shade').hidden=$('loading').hidden=false;$('actions').hidden=true;
 let message=l('WebGL 2와 그래픽 가속을 켜고 새로고침해 주세요.','Enable WebGL 2 and graphics acceleration, then reload.');
 $('loading').dataset.ko=$('loading').dataset.en=$('loading').textContent=message};
canvas.addEventListener('webglcontextlost',failed);
var Module={canvas,onAbort:failed};
