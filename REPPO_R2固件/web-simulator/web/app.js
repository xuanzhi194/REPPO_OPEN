/* The canvas is painted by LVGL/WASM. No screen layout is recreated here. */
const $ = (id) => document.getElementById(id);
const pageMeta = [
  ['启动动画','◉'],['主页','⌂'],['待办清单','☷'],['待办详情','▣'],['恢复待办','↶'],
  ['时钟','◷'],['番茄钟 / 秒表','◴'],['设置','⚙'],['Wi-Fi 配置','⌁'],['完成记录','✓'],
  ['答案之书','✧'],['答案生成','◌'],['答案结果','✦'],['图片展示','▧'],['扭蛋机','♧'],
  ['游戏','♢'],['专注养树','♧'],['电子书','▤']
];
const canvas = $('display');
const ctx = canvas.getContext('2d', {alpha:false});
const image = ctx.createImageData(320,170);
let runtime, state, pages = [], selectedName = '', lastWidgetSignature = '', paused = false;
let toastTimer, eventCount = 0, lastPage = '', frames = 0, pointerPressed = false;
const events = [];
const KEY = {NEXT:9, PREV:11, ENTER:10, RIGHT:19, LEFT:20, ESC:27};
const leds = Array.from({length:10},(_,i)=>{
  const led=document.createElement('span');led.className='led';led.dataset.index=i;led.dataset.rgb='0,0,0';$('ledBar').append(led);return led;
});
const ledValues = Array.from({length:10},(_,i)=>{
  const cell=document.createElement('span');cell.textContent=String(i+1);cell.title='0,0,0';$('ledValues').append(cell);return cell;
});
function updateLED(rgb,updates,on,level){
  rgb.forEach((_,i)=>{if(i%3)return;const n=i/3,r=rgb[i],g=rgb[i+1],b=rgb[i+2],max=Math.max(r,g,b);
    const color=max?`rgb(${Math.round(r/max*255)},${Math.round(g/max*255)},${Math.round(b/max*255)})`:'transparent';
    leds[n].dataset.rgb=[r,g,b].join(',');leds[n].style.setProperty('--led-color',color);leds[n].style.opacity=max?Math.pow(max/255,.55):0;
    ledValues[n].title=`LED ${n+1}: ${r}, ${g}, ${b}`;ledValues[n].style.background=color;ledValues[n].style.opacity=max?Math.max(.3,max/255):.2;
  });
  $('ledFrames').textContent=`输出 ${updates} 帧`;$('ledBar').dataset.frames=updates;
  $('displayWrap').classList.toggle('display-off',!on);$('displayWrap').style.setProperty('--backlight',on?(.55+level*.1125):0);
}
const seconds = (value) => {
  const n = Math.max(0,Math.floor(value));
  return [Math.floor(n/3600),Math.floor(n/60)%60,n%60].map(v=>String(v).padStart(2,'0')).join(':');
};
function toast(text) {
  $('toast').textContent=text; $('toast').classList.add('show'); clearTimeout(toastTimer);
  toastTimer=setTimeout(()=>$('toast').classList.remove('show'),2600);
}
function call(name, types = [], args = [], result = null) {
  if (!runtime) { toast('运行时正在加载'); return null; }
  return runtime.ccall(name,result,types,args);
}
function log(text) {
  events.unshift({text,time:new Date().toLocaleTimeString('zh-CN',{hour12:false})});
  if(events.length>80)events.pop(); eventCount++; $('logCount').textContent=eventCount;
  renderLog();
}
function renderLog() {
  $('eventLog').replaceChildren();
  if(!events.length){const p=document.createElement('p');p.className='empty';p.textContent='等待运行事件';$('eventLog').append(p);}
  for(const e of events){const row=document.createElement('div');row.className='event-entry';const time=document.createElement('time');time.textContent=e.time;const p=document.createElement('p');p.textContent=e.text;row.append(time,p);$('eventLog').append(row);}
}
function renderPages() {
  const q=$('pageSearch').value.trim().toLowerCase(); $('pages').replaceChildren();
  pages.forEach((name,i)=>{
    const label=pageMeta[i]?.[0]||name;
    if(q&&!label.toLowerCase().includes(q)&&!name.includes(q))return;
    const button=document.createElement('button');button.className='page-button'+(name===state?.screen?' active':'');button.dataset.screen=name;button.title=name;button.setAttribute('aria-label',`打开${label}`);
    const icon=document.createElement('span');icon.className='page-icon';icon.textContent=pageMeta[i]?.[1]||'▣';
    const text=document.createElement('span');text.textContent=label;
    const index=document.createElement('span');index.className='page-index';index.textContent=String(i+1).padStart(2,'0');button.append(icon,text,index);
    button.onclick=()=>{selectedName='';call('sim_load_screen',['number'],[i]);};$('pages').append(button);
  });
}
function selectWidget(name) {
  selectedName=name;lastWidgetSignature='';renderWidgets();renderDetail(true);
}
function renderWidgets() {
  if(!state)return;
  const signature=JSON.stringify(state.widgets.map(w=>[w.name,w.text,w.visible,w.focused]))+selectedName+$('showHidden').checked;
  if(signature===lastWidgetSignature){renderDetail(false);return;}lastWidgetSignature=signature;
  $('widgets').replaceChildren();
  for(const w of state.widgets){
    if(!w.visible&&!$('showHidden').checked)continue;
    const row=document.createElement('button');row.className='widget-row'+(w.focused?' focused':'')+(w.name===selectedName?' selected':'')+(!w.visible?' invisible':'');row.dataset.widget=w.name;
    const icon=document.createElement('span');icon.className='widget-symbol';icon.textContent=w.type==='text'?'T':(w.clickable?'◇':'▧');
    const summary=document.createElement('div');summary.className='widget-summary';
    const title=document.createElement('span');title.textContent=w.name.replace(state.screen+'_','');summary.append(title);
    if(w.text){const small=document.createElement('small');small.textContent=w.text;summary.append(small);}
    row.append(icon,summary);if(w.focused){const mark=document.createElement('span');mark.className='focused-marker';row.append(mark);}row.onclick=()=>selectWidget(w.name);$('widgets').append(row);
  }
  if(!$('widgets').children.length){const p=document.createElement('div');p.className='empty';p.textContent='此页面由业务代码动态创建控件。';$('widgets').append(p);}
  renderDetail(false);
}
function renderDetail(changeText) {
  const w=state?.widgets.find(w=>w.name===selectedName);
  $('widgetDetail').classList.toggle('hidden',!w);$('selectionOutline').style.display=w?.visible?'block':'none';
  if(!w)return;
  $('widgetName').textContent=w.name;$('widgetPosition').textContent=`${w.x}, ${w.y}`;$('widgetSize').textContent=`${w.w} × ${w.h}`;$('widgetState').textContent=(!w.visible?'隐藏':w.focused?'获得焦点':'显示');
  $('textEditor').classList.toggle('hidden',w.type!=='text');if(changeText)$('widgetText').value=w.text||'';
  Object.assign($('selectionOutline').style,{left:(w.x/320*100)+'%',top:(w.y/170*100)+'%',width:(w.w/320*100)+'%',height:(w.h/170*100)+'%'});
}
function updateState(next) {
  state=next;window.reppoState=state;
  $('uptime').textContent=seconds(next.tick/1000).slice(next.tick<3600000?3:0);
  $('todoMetric').replaceChildren();$('todoMetric').append(String(next.todo));const slash=document.createElement('em');slash.textContent='/';$('todoMetric').append(slash,String(next.done));$('timerMetric').textContent=seconds(next.timerSeconds);
  if(lastPage!==next.screen){lastPage=next.screen;selectedName='';lastWidgetSignature='';const i=pages.indexOf(next.screen);$('screenTitle').textContent=i<0?'灵感库':pageMeta[i]?.[0]||next.screen;renderPages();log(`页面进入：${$('screenTitle').textContent}`);}
  $('wifi').checked=next.wifi;$('ble').checked=next.ble;renderWidgets();
}
function point(event, down) {
  if(!runtime)return;
  const r=canvas.getBoundingClientRect();
  call('sim_pointer',['number','number','number'],[Math.floor((event.clientX-r.left)*320/r.width),Math.floor((event.clientY-r.top)*170/r.height),down?1:0]);
}
canvas.addEventListener('pointerdown',event=>{pointerPressed=true;canvas.focus({preventScroll:true});canvas.setPointerCapture(event.pointerId);point(event,true);event.preventDefault();});
canvas.addEventListener('pointermove',event=>{if(pointerPressed)point(event,true);});
canvas.addEventListener('pointerup',event=>{pointerPressed=false;point(event,false);});
canvas.addEventListener('pointercancel',event=>{pointerPressed=false;point(event,false);});
canvas.addEventListener('contextmenu',e=>e.preventDefault());
function tapKey(key) {call('sim_key',['number','number'],[key,1]);call('sim_key',['number','number'],[key,0]);}
let knobAngle=0;
function turnEncoder(direction){
  call('sim_encoder',['number'],[direction]);knobAngle+=direction*18;
  $('rotary').style.setProperty('--knob-angle',knobAngle+'deg');
}
document.querySelectorAll('[data-turn]').forEach(b=>b.onclick=()=>turnEncoder(Number(b.dataset.turn)));
let rotaryDrag=null, suppressRotaryClick=false;
const rotary=$('rotary');
rotary.onclick=()=>{if(suppressRotaryClick){suppressRotaryClick=false;return;}tapKey(KEY.ENTER);};
rotary.addEventListener('pointerdown',event=>{
  const r=rotary.getBoundingClientRect(),cx=r.left+r.width/2,cy=r.top+r.height/2;
  rotaryDrag={cx,cy,startX:event.clientX,startY:event.clientY,lastX:event.clientX,angle:Math.atan2(event.clientY-cy,event.clientX-cx),pending:0,moved:false,
    centered:Math.hypot(event.clientX-cx,event.clientY-cy)<r.width*.2};
  suppressRotaryClick=false;rotary.setPointerCapture(event.pointerId);event.preventDefault();
});
rotary.addEventListener('pointermove',event=>{
  if(!rotaryDrag)return;const d=rotaryDrag;
  if(!d.moved&&Math.hypot(event.clientX-d.startX,event.clientY-d.startY)<6)return;d.moved=true;
  const angle=Math.atan2(event.clientY-d.cy,event.clientX-d.cx);
  const change=d.centered?(event.clientX-d.lastX)/12:Math.atan2(Math.sin(angle-d.angle),Math.cos(angle-d.angle))/(Math.PI/10);
  d.lastX=event.clientX;d.angle=angle;d.pending+=change;
  while(Math.abs(d.pending)>=1){const direction=Math.sign(d.pending);turnEncoder(direction);d.pending-=direction;}
});
function endRotaryDrag(){if(rotaryDrag)suppressRotaryClick=rotaryDrag.moved;rotaryDrag=null;}
rotary.addEventListener('pointerup',endRotaryDrag);rotary.addEventListener('pointercancel',()=>{rotaryDrag=null;suppressRotaryClick=true;});
let lastRotaryWheel=0;rotary.addEventListener('wheel',event=>{event.preventDefault();const now=performance.now();if(now-lastRotaryWheel<70)return;lastRotaryWheel=now;turnEncoder(event.deltaY>0?1:-1);},{passive:false});
const held=new Map();
document.addEventListener('keydown',event=>{
  if(!runtime||event.target.closest('input,textarea,select'))return;
  let code;
  if(event.key==='ArrowRight'||event.key==='ArrowDown')code=event.shiftKey?KEY.RIGHT:KEY.NEXT;
  if(event.key==='ArrowLeft'||event.key==='ArrowUp')code=event.shiftKey?KEY.LEFT:KEY.PREV;
  if(event.key==='Enter'||event.key===' ')code=KEY.ENTER;
  if(event.key==='Tab')code=event.shiftKey?KEY.PREV:KEY.NEXT;
  if(event.key==='Escape')code=KEY.ESC;
  if(!code)return;event.preventDefault();if(event.repeat)return;
  held.set(event.code,code);call('sim_key',['number','number'],[code,1]);
  if(code===KEY.NEXT||code===KEY.PREV){knobAngle+=(code===KEY.NEXT?1:-1)*18;rotary.style.setProperty('--knob-angle',knobAngle+'deg');}
});
document.addEventListener('keyup',event=>{const code=held.get(event.code);if(code){event.preventDefault();call('sim_key',['number','number'],[code,0]);held.delete(event.code);}});
window.addEventListener('blur',()=>{for(const code of held.values())call('sim_key',['number','number'],[code,0]);held.clear();if(pointerPressed){pointerPressed=false;call('sim_pointer',['number','number','number'],[0,0,0]);}});
let lastWheel=0;canvas.addEventListener('wheel',event=>{event.preventDefault();const now=performance.now();if(now-lastWheel<70)return;lastWheel=now;turnEncoder(event.deltaY>0?1:-1);},{passive:false});
function updateRunStatus(){
  $('runtimeStatus').textContent=paused?'已暂停时间':'设备运行中';$('runtimeDot').className='dot '+(paused?'paused':'ready');$('pause').textContent=paused?'▶ 继续':'Ⅱ 暂停';
  call('sim_speed',['number'],[paused?0:Number($('speed').value)]);
}
$('pause').onclick=()=>{paused=!paused;updateRunStatus();};$('speed').onchange=updateRunStatus;
$('advance').onclick=()=>{call('sim_advance',['number'],[10000]);log('模拟时间前进 10 秒。');};
$('home').onclick=()=>call('sim_load_screen',['number'],[pages.indexOf('screen_main')]);
$('restart').onclick=()=>location.reload();
$('screenshot').onclick=()=>{const a=document.createElement('a');a.href=canvas.toDataURL('image/png');a.download=`reppo-${state?.screen||'ui'}-${Date.now()}.png`;a.click();toast('已导出 320×170 原始屏幕截图');};
$('pageSearch').oninput=renderPages;$('showHidden').onchange=()=>{lastWidgetSignature='';renderWidgets();};
$('applyText').onclick=()=>{const ok=call('sim_set_text',['string','string'],[selectedName,$('widgetText').value],'number');toast(ok?'运行时文本已更新':'请选择文本控件');};
$('focusWidget').onclick=()=>{const ok=call('sim_focus_widget',['string'],[selectedName],'number');toast(ok?'已定位旋钮焦点，可按 Enter 触发':'这个控件没有加入设备按键焦点组');};
document.querySelectorAll('[data-tab]').forEach(button=>button.onclick=()=>{document.querySelectorAll('[data-tab]').forEach(b=>{b.setAttribute('aria-selected',String(b===button));$('panel-'+b.dataset.tab).classList.toggle('hidden',b!==button);});});
function hardware(){ $('batteryValue').textContent=$('battery').value+'%';call('sim_hardware',['number','number','number'],[Number($('battery').value),$('wifi').checked?1:0,$('ble').checked?1:0]); }
$('battery').oninput=hardware;$('wifi').onchange=hardware;$('ble').onchange=hardware;
$('charging').onchange=()=>call('sim_charging',['number'],[$('charging').checked?1:0]);
function tilt(){const x=Number($('imuX').value),y=Number($('imuY').value);$('imuXValue').textContent=x.toFixed(2)+' g';$('imuYValue').textContent=y.toFixed(2)+' g';call('sim_imu',['number','number'],[x,y]);}
$('imuX').oninput=tilt;$('imuY').oninput=tilt;$('imuReset').onclick=()=>{$('imuX').value=$('imuY').value=0;tilt();};
$('todoForm').onsubmit=event=>{event.preventDefault();const ok=call('sim_add_todo',['string','number'],[$('todoName').value,Number($('todoMinutes').value)],'number');toast(ok?'已添加待办':'添加失败：名称为空或列表已满');if(ok)$('todoName').value='';};
$('ideaForm').onsubmit=event=>{event.preventDefault();const ok=call('sim_add_inspiration',['string','string'],[$('ideaTitle').value,$('ideaText').value],'number');toast(ok?'已保存灵感':'保存失败');if(ok){$('ideaTitle').value='';$('ideaText').value='';}};
$('clearLog').onclick=()=>{events.length=0;eventCount=0;$('logCount').textContent=0;renderLog();};
async function boot(){
  try{
    const response=await fetch('build-info.json');if(!response.ok)throw new Error('构建清单无法加载');const info=await response.json();pages=info.screens;$('pageCount').textContent=pages.length;renderPages();
    if(typeof createReppo!=='function')throw new Error('运行时文件未加载，请先执行 build.py');
    runtime=await createReppo({
      locateFile:path=>new URL(path,location.href).href,
      onSimFrame:data=>{image.data.set(data);ctx.putImageData(image,0,0);frames++;$('loading').classList.add('hidden');},
      onSimState:updateState,onSimEvent:log,onSimLED:updateLED,
      print:text=>log(text),printErr:text=>log(text),
      onAbort:reason=>fail(new Error(String(reason))),
    });
    window.reppoRuntime=runtime;
    document.querySelectorAll('#pause,#advance,#home,#screenshot').forEach(b=>b.disabled=false);updateRunStatus();
  }catch(error){fail(error);}
}
function fail(error){$('runtimeStatus').textContent='运行异常';$('runtimeDot').className='dot error';$('loading').classList.remove('hidden');$('loadingTitle').textContent='模拟器启动失败';$('loadingDetail').textContent=error.message;$('loading').querySelector('.spinner').style.display='none';log(error.message);console.error(error);}
boot();
