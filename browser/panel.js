/* SPDX-License-Identifier: MPL-2.0 */
const svg=$('panel'), P=fm1Panel(svg), NS=svg.namespaceURI
const defs=P.el('defs',{})
function ramp(id,colors,attrs={}){
  const grad=P.el('linearGradient',{id,x1:0,y1:0,x2:0,y2:1,...attrs},defs)
  colors.forEach(([offset,color])=>P.el('stop',{offset,'stop-color':color},grad))
}
ramp('alloy',[[0,'#686a70'],[.011,'#46474c'],[.25,'#3d3f43'],[1,'#323337']],{x2:.13})
ramp('dial',[[0,'#646c70'],[.05,'#464e52'],[.22,'#343a3d'],[1,'#171a1d']],{x2:.34})
ramp('cap',[[0,'#596164'],[.06,'#40484b'],[.9,'#303539'],[1,'#292f30']])
ramp('ivory',[[0,'#fff'],[.12,'#edeee7'],[.8,'#daddd5'],[.94,'#d4d8cf'],[1,'#a5aaa4']])
ramp('smoke',[[0,'#adb0b4'],[.08,'#93969a'],[.9,'#818588'],[1,'#56595d']])
const body=svg.querySelector('rect')
body.setAttribute('fill','url(#alloy)')
body.setAttribute('stroke','#576166')
body.setAttribute('stroke-width',1.5)
for(const [x,y] of [[40,41],[960,41],[40,315],[960,315]]){
  P.el('circle',{cx:x,cy:y,r:5.4,fill:'#202729',stroke:'#646c6d','stroke-width':.6})
  P.el('path',{d:`M${x-2},${y+2}l4 -4`,stroke:'#0d1112','stroke-width':2})
}
P.text(svg,418,311,'T U M B L E    /    D E V   3',14).setAttribute('class','tag')
for(const g of [...P.buttons,...P.keys].map(o=>o.g)){
  const face=g.firstChild,lip=face.cloneNode(false)
  lip.setAttribute('transform','translate(0 3)')
  lip.setAttribute('fill','#141718')
  lip.setAttribute('class','lip')
  lip.setAttribute('stroke','#13171a')
  g.prepend(lip)
}
for(const k of Object.values(P.knobs)){
  const {g,x,y,r}=k
  const face=g.querySelector('.knobface')
  const foot=P.el('circle',{cx:x,cy:y+3,r:r+1,fill:'#121619'},g)
  g.insertBefore(foot,face)
  for(let i=-10;i<=10;i++){
    const mark=P.el('path',{d:`M${x} ${y-r-8}v${i%5?2:4}`,stroke:i%5?'#748084':'#a8b6b6','stroke-width':i%5?1:1.7,transform:`rotate(${i*13} ${x} ${y})`},g)
    g.insertBefore(mark,face)
  }
  k.ind.setAttribute('stroke','#f8f7ec')
}
const pages=[
  ['HOME','Length Hits Shift Motion','Tap a white key for a hit or hold for an accent. Tap SEQ for lengths. Tap SAVE for Snapshot, then stop and wait for SAVED.'],
  ['ARP','Note Pitch-len Key Scale','Tap a step to pin it. Hold a step and turn knob 1 to tune it. REC arms a one-loop take.'],
  ['EDIT','Level-A Level-B Level-C Level-D','Mix all four parts. Each knob sets the level of one part, from A on the left to D on the right.'],
  ['ENV','Color-A Color-B Color-C Color-D','Turn a knob to change the tone of its part. Try the fourth knob on the Pluck.'],
  ['LFO','Motion-A Motion-B Motion-C Motion-D','Each knob changes how much its rhythm can move between loops. Try this with Chance or Wander.'],
  ['FX','Level Color Space Swing','Set level and color for the selected part. Add room or swing across the whole groove.'],
  ['GLO','Tempo Swing Space Part','Adjust tempo, swing and room for the whole groove. Turn knob 4 to select a part silently.'],
  ['SEQ','Length-A Length-B Length-C Length-D','Knobs 1–4 set lengths A–D. Tap a white key to set the selected length. HOME edits hits. Hold SEQ to jumble.']
]
const patches=['Undertow','Five over four','After Rain','Loose Change','Low Tide','Night Bus','Driftwood','Blank','Snapshot']
const sounds=['Round','Felt','Sub','Knock','Rim','Brush','Clap','Block','Mist','Tick','Sand','Open','Glass','Pluck','Reed','Drop']
const modes=['Hand','Four','Backbeat','Offbeat','Pocket','Skip','Euclid','Wander','Chance','Reply']
const colors=['#ff805c','#f3cb72','#79d8c2','#b5a2ff']
const btnNames=['Level, color, space and swing','Catch rhythms','Mix tone colors','Mix rhythm motion','Mix levels','Tempo, swing, space and part','Edit the selected rhythm','Tap for a snapshot · Hold for six groove slots','Edit pitch','Tap to set lengths · Hold to jumble unlocked parts','Play or stop','Record one pitch cycle','Undo','Redo']
const blackNames=['A','B','C','D','Mute','Sounds','Beats','Length','Lock','Solo','Notes']
const blackDesc=['Play and select A','Play and select B','Play and select C','Play and select D','Mute selected part','Shuffle sounds','Shuffle rhythms','Shuffle lengths','Lock selected part','Solo selected part','Roll notes for selected part']
const letters=Array(27),keyMap={}
for(const [keys,map] of [[PANEL_WHITE_K,'qwertyuiasdfghjk'],[PANEL_BLACK_K,'1234567890-']]){
  keys.forEach((id,i)=>{letters[id]=map[i];keyMap[map[i]]=id})
}
const help=$('help'),magnify=$('magnify')
$('labels').onclick=()=>{
  const on=!document.body.classList.toggle('bare')
  $('labels').setAttribute('aria-pressed',String(on))
}
$('guide').onclick=()=>{
  releaseAll()
  help.showModal()
  help.scrollTop=0
}
$('scope').onclick=$('zoom').onclick=()=>{magnify.showModal();copyLCD()}
for(const dlg of [help,magnify]){
  dlg.querySelector('.close').onclick=()=>dlg.close()
  dlg.addEventListener('click',e=>{if(e.target===dlg&&e.clientX!==0){
    const b=dlg.getBoundingClientRect()
    if(e.clientX<b.left||e.clientX>b.right||e.clientY<b.top||e.clientY>b.bottom)dlg.close()
  }})
}
for(const [name,params] of pages){
  const row=document.createElement('div')
  row.innerHTML='<b>'+name+'</b><span>'+params.replaceAll('-',' ').split(/ (?=[A-Z][a-z])/).join(' · ')+'</span>'
  $('table').append(row)
}
function caption(g,x,y,txt,size=14,color='#d8dcdd'){
  const text=P.text(g,x,y,txt,size,color)
  text.setAttribute('class','overlay')
  return text
}
const kNames=P.byRole.slice(3).map(k=>caption(k.g,k.x,145,'',15))
caption(P.byRole[0].g,215,145,'Sound')
caption(P.byRole[1].g,215,249,'Rhythm')
const roles=['Tone','Catch','Colors','Motion','Levels','Global','Rhythm','Memory','Pitch','Lengths']
const bNames=roles.map((t,id)=>{
  const g=P.buttons[id].g,f=g.querySelector('.btnface')
  const x=+f.getAttribute('x')+27,y=+f.getAttribute('y')
  return caption(g,x,y+45,t,12,'#ced2d3')
})
// Secondary legends leave the printed hardware labels visible.
for(let id=0;id<10;id++)P.buttons[id].g.querySelector('.btn').setAttribute('dy',-6)
caption(P.buttons[12].g,113,332,'Undo')
caption(P.buttons[13].g,211,332,'Redo')
let info,msgTimer
const context2d=id=>$(id).getContext('2d',{alpha:false})
const lcd=context2d('lcd'),field=context2d('field'),large=context2d('large')
const imageData=lcd.createImageData(240,240)
const colorLut=new Uint32Array(65536),rgba=new Uint32Array(imageData.data.buffer)
for(let v=0;v<65536;v++){
  const p=((v>>8)|(v<<8))&65535
  colorLut[v]=0xff000000 | ((p&31)*255/31<<16) | ((p>>5&63)*255/63<<8) | ((p>>11)*255/31|0)
}
function say(msg){
  clearTimeout(msgTimer);$('status').textContent=msg
  msgTimer=setTimeout(()=>$('status').textContent='',2300)
}
function copyLCD(){large.drawImage($('lcd'),0,0)}
function label(el,val){if(el.textContent!==val)el.textContent=val}
function describe(g,val){
  if(g.getAttribute('aria-label')!==val){
    label(g.querySelector('title'),val);g.setAttribute('aria-label',val)
  }
}
function paint({pixels,bank:written,info:a,lights:[b,k,db,dk]}){
  for(let i=0;i<pixels.length;i++)rgba[i]=colorLut[pixels[i]]
  lcd.putImageData(imageData,0,0)
  field.drawImage($('lcd'),0,0)
  if(magnify.open)copyLCD()
  P.lights(b|((b>>14&1)<<10),k,db,dk)
  const [page,patch,run,part,sound,mode,step,pitch,arm,left,degree,length,plen,pins,mutes,locks,grooves,slot,used,source,blocked]=a
  if(blocked&&!info?.[20])warn('The saved bank could not be verified. Writing is disabled to protect the original.')
  if(written&&!blocked){
    keepBank(written)
    say(sessionOnly?'This session only':'Saved in this browser')
  }
  if(info&&a.every((v,i)=>i===6||v===info[i]))return
  info=a
  const [name,names,hint]=pages[page]
  document.documentElement.style.setProperty('--accent',colors[part])
  label($('patchId'),source?'Grooves':patch===8?'Quick save':'Preset 0'+(patch+1))
  label($('patch'),source?'Slot 0'+source:patches[patch])
  $('play').classList.toggle('on',!!run)
  label($('verb'),run?'Stop':'Play')
  label($('part'),'ABCD'[part])
  label($('sound'),sounds[sound])
  label($('mode'),modes[mode])
  label($('run'),left?'Rec '+left:arm?'Armed':(mutes>>part)&1?'Muted':(locks>>part)&1?'Locked':run?'Playing':'Ready')
  $('run').classList.toggle('rec',!!(left||arm))
  const occupied=(used>>slot)&1
  const slotText='Slot '+(slot+1)
  const storeAction=blocked?'Writing is disabled.':
    'Hold SAVE 1s to '+(occupied?'replace. ':'store. ')+(run?'Stop and wait for SAVED.':'Wait for SAVED.')
  const bankHint='White keys 1–6 select. '+(occupied?'SEL loads. ':'')+storeAction+' HOME exits.'
  label($('page'),grooves?'Grooves':name)
  $('steps').classList.toggle('slot',!!grooves)
  label($('steps'),grooves?slotText+(occupied?' · Filled':' · Empty'):length+' steps'+(pitch?'  /  '+plen+' pitch':'  /  Pitch off'))
  label($('hint'),grooves?bankHint:left?'Recording pitch on part '+'ABCD'[part]+'. Move knob 1 or let a note hold. Pins stay put.':
    arm?'Turn knob 1 to start recording. Each click is one scale degree. Pinned steps keep their notes.':
    page===7&&((locks>>part)&1)?'Part '+'ABCD'[part]+' is locked. Tap Lock to change its length, or turn another part’s knob.':hint)
  label(bNames[1],grooves?'Load':page===1?'On/off':'Catch')
  label(bNames[6],grooves?'Back':roles[6])
  label(bNames[7],grooves?'Hold 1s':roles[7])
  describe($('b1'),'SEL · '+(grooves?'Load slot '+(slot+1):page===1?'Switch pitch on or off':'Catch rhythms'))
  describe($('b6'),'HOME · '+(grooves?'Exit Grooves':btnNames[6]))
  describe($('b7'),'SAVE · '+(grooves?slotText+' · '+storeAction:btnNames[7]))
  const labels=names.split(' ')
  kNames.forEach((el,i)=>{
    const val=labels[i].replace('-',' ')
    label(el,val)
    describe(P.byRole[3+i].g,'Knob '+(i+1)+' · '+(page===1&&i===1?'Pitch length':val))
  })
  describe(P.byRole[0].g,'Select sound · '+sounds[sound])
  describe(P.byRole[1].g,'Select rhythm · '+modes[mode])
  describe(P.byRole[2].g,'Select preset · '+patches[patch])
  PANEL_WHITE_K.forEach((id,i)=>{
    const g=P.keys[id].g
    const active=grooves?i<6:page===7||i<(page===1?plen:length)
    g.classList.toggle('out',!active)
    const action=grooves?(i<6?'Select slot '+(i+1)+((used>>i)&1?' · Filled':' · Empty'):'Unused in Grooves'):
      page===7?'Set length of '+'ABCD'[part]+' to '+(i+1):
      'Step '+(i+1)+' · '+(page===1?((pins>>i)&1?'Unpin note':'Pin note'):'Toggle hit')
    describe(g,action+' · '+letters[id].toUpperCase())
  })
}
function identify(g,name,role='button'){
  g.setAttribute('role',role);g.setAttribute('aria-label',name);g.setAttribute('tabindex','0')
  P.el('title',{},g).textContent=name
}
function tap(id){dispatch('tap',id)}
function turn(k,n){
  if(!n)return
  if(k.role==='master'){
    master=clamp(master+n*72,0,4096)
    dispatch('master',master)
    k.angle=master/4096*270-135
    say('Master '+Math.round(master/4096*100)+'%')
  }else{
    dispatch('enc',k.role,n)
    k.angle=(k.angle+n*11)%360
  }
  k.ind.setAttribute('transform',`rotate(${k.angle} ${k.x} ${k.y})`)
}
function wireKnob(el,k){
  let drag
  el.addEventListener('pointerdown',e=>{
    if(e.button!==0||drag)return
    el.setPointerCapture(e.pointerId);k.g.classList.add('pressed')
    drag={y:e.clientY,id:e.pointerId,moved:false}
    if(!context)startAudio()
  })
  el.addEventListener('pointermove',e=>{
    if(drag?.id!==e.pointerId)return
    const px=e.shiftKey?24:k.role<=2?18:info[0]===1||info[0]===7?10:5
    let steps=Math.trunc((drag.y-e.clientY)/px)
    if(steps){drag.moved=true;drag.y-=steps*px;turn(k,steps)}
  })
  function drop(e){
    if(drag?.id!==e.pointerId)return
    if(!drag.moved&&e.type==='pointerup')turn(k,e.shiftKey?-1:1)
    drag=null;k.g.classList.remove('pressed')
  }
  for(const type of ['pointercancel','pointerup','lostpointercapture'])el.addEventListener(type,drop)
  let acc=0,prev=0
  el.addEventListener('wheel',e=>{
    if(e.ctrlKey)return
    e.preventDefault()
    let d=e.deltaY
    if(e.timeStamp-prev>130||Math.sign(d)!==Math.sign(acc))acc=0
    prev=e.timeStamp
    acc+=d*(e.deltaMode?16:1)
    const unit=k.role<=2?48:20
    if(Math.abs(acc)>=unit){
      turn(k,-Math.sign(acc)*Math.min(k.role<=2||e.shiftKey?1:4,Math.trunc(Math.abs(acc)/unit)))
      acc=0
    }
  },{passive:false})
  el.addEventListener('keydown',e=>{
    if(['ArrowRight','ArrowUp','Enter','ArrowLeft','ArrowDown'].includes(e.key)){
      e.preventDefault()
      turn(k,e.key==='ArrowLeft'||e.key==='ArrowDown'?-1:1)
    }
  })
}
for(const k of Object.values(P.knobs)){
  identify(k.g,({MASTER:'Master volume',SELECT:'Select sound',PRESETS:'Choose preset',ALGORITHM:'Select rhythm'})[k.label]||k.name)
  wireKnob(k.g,k)
}
P.knobs.MASTER.ind.setAttribute('transform',`rotate(${master/4096*270-135} 105 100)`)
$('play').onclick=()=>tap(10)
$('prev').onclick=()=>turn(P.byRole[2],-1)
$('next').onclick=()=>turn(P.byRole[2],1)
const holds=new Map([[PANEL_BTN.SEQ,new Set()],[PANEL_BTN.SAVE,new Set()]])
function pressButton(bit,source){
  const sources=holds.get(bit)
  if(!sources.size){
    P.buttons[bit].g.classList.add('pressed')
    dispatch('button',bit,true)
  }
  sources.add(source)
}
function releaseButton(source){
  for(const [bit,sources] of holds){
    if(!sources.delete(source)||sources.size)continue
    P.buttons[bit].g.classList.remove('pressed')
    dispatch('button',bit,false)
  }
}
for(const {g,bit,label:name} of P.buttons){
  g.id='b'+bit
  identify(g,name+' · '+btnNames[bit])
  if(holds.has(bit)){
    g.setAttribute('aria-keyshortcuts',bit===PANEL_BTN.SEQ?'Z Enter':'X Enter')
    g.addEventListener('contextmenu',e=>e.preventDefault())
    g.addEventListener('pointerdown',e=>{
      if(e.button!==0)return
      g.setPointerCapture(e.pointerId)
      pressButton(bit,e.pointerId)
    })
    for(const type of ['pointerup','pointercancel','lostpointercapture'])
      g.addEventListener(type,e=>releaseButton(e.pointerId))
    g.addEventListener('keydown',e=>{if(e.key==='Enter'&&!e.repeat)pressButton(bit,'enter')})
    g.addEventListener('blur',()=>releaseButton('enter'))
    continue
  }
  g.addEventListener('pointerdown',e=>{
    if(e.button!==0)return
    g.setPointerCapture(e.pointerId)
    g.classList.add('pressed')
    tap(bit)
  })
  g.addEventListener('lostpointercapture',()=>g.classList.remove('pressed'))
  g.addEventListener('keydown',e=>{if(e.key==='Enter'&&!e.repeat)tap(bit)})
}
const held=new Map()
function release(id){
  const note=held.get(id)
  if(note===undefined)return
  held.delete(id)
  if([...held.values()].some(h=>h.i===note.i))return
  P.keys[note.i].g.classList.remove('pressed')
  dispatch('key',note.i,0,0)
}
function hold(id,i,p){
  let note=held.get(id)
  if(note?.i!==i){
    release(id)
    note={i,v:Math.round(43+p*84),force:-1}
    held.set(id,note)
    P.keys[i].g.classList.add('pressed')
  }
  const force=i<20?Math.round(p*950):0
  if(note.force!==force){
    note.force=force
    dispatch('key',i,note.v,force)
  }
}
function slide(e){
  const key=document.elementFromPoint(e.clientX,e.clientY)?.closest('[data-key]')
  let i=key?+key.dataset.key:held.get(e.pointerId)?.i
  if(i===undefined)return
  const old=held.get(e.pointerId)?.i
  // A horizontal gesture may paint hits, but should never sweep shuffle keys.
  if(old!==undefined&&old!==i&&(!PANEL_WHITE_K.includes(i)||!PANEL_WHITE_K.includes(old)))return
  const r=P.keys[i].g.querySelector('.keyface').getBoundingClientRect()
  hold(e.pointerId,i,clamp((e.clientY-r.top)/r.height,0,1))
}
P.keys.forEach(({g,name},i)=>{
  const f=g.querySelector('.keyface'),x=Number(f.getAttribute('x'))+Number(f.getAttribute('width'))/2
  const upper=f.classList.contains('black'),y=Number(f.getAttribute('y'))+Number(f.getAttribute('height'))-19

  const b=PANEL_BLACK_K.indexOf(i),w=PANEL_WHITE_K.indexOf(i)
  const role=upper?blackNames[b]:String(w+1)
  const text=caption(g,x,y-(upper?18:43),role,upper?(b<4?26:14):25,'#202326')
  text.style.letterSpacing='0'
  caption(g,x,y,letters[i].toUpperCase(),upper?13:16,'#414448')
  if(upper&&b<4){
    const bar=P.el('rect',{x:x-9,y:y-57,width:18,height:5,rx:2,fill:colors[b],class:'overlay','pointer-events':'none'},g)
    bar.setAttribute('stroke','#20232666')
  }
  if(!upper&&w%4===0)P.el('rect',{x:x-8,y:y-97,width:16,height:3,rx:1.5,fill:'#404548',class:'overlay','pointer-events':'none'},g)
  g.dataset.key=i
  identify(g,(upper?blackDesc[b]:name)+' · '+letters[i].toUpperCase())
  g.setAttribute('aria-keyshortcuts',letters[i])
  g.addEventListener('pointerdown',e=>{
    if(e.button!==0)return
    e.preventDefault()
    g.setPointerCapture(e.pointerId);slide(e)
  })
  g.addEventListener('pointermove',e=>{if(held.has(e.pointerId))slide(e)})
  for(const ev of ['lostpointercapture','pointerup','pointercancel'])g.addEventListener(ev,e=>release(e.pointerId))
  g.addEventListener('keydown',e=>{if(e.key==='Enter')hold('enter',i,.65)})
})
const keyId=e=>e.code==='Minus'?'-':e.code.replace(/^(Digit|Key)/,'').toLowerCase()
window.addEventListener('keydown',e=>{
  if(e.altKey||e.ctrlKey||e.metaKey||help.open)return
  if(e.code==='KeyZ'||e.code==='KeyX'){
    e.preventDefault();if(!e.repeat)pressButton(e.code==='KeyZ'?PANEL_BTN.SEQ:PANEL_BTN.SAVE,keyId(e));return
  }
  if(e.code==='KeyC'||(e.code==='Escape'&&info?.[16]&&!magnify.open)){
    e.preventDefault();if(!e.repeat)tap(e.code==='KeyC'?PANEL_BTN.SEL:PANEL_BTN.HOME);return
  }
  if(e.code==='Space'){
    e.preventDefault();if(!e.repeat)tap(10);return
  }
  const ch=keyId(e),i=keyMap[ch]
  if(i===undefined)return
  e.preventDefault()
  if(!e.repeat)hold(ch,i,e.shiftKey?.94:.58)
})
window.addEventListener('keyup',e=>{
  const id=e.key==='Enter'?'enter':keyId(e)
  releaseButton(id)
  release(id)
})
function releaseAll(){
  for(const sources of holds.values())for(const id of sources)releaseButton(id)
  for(const id of Array.from(held.keys()))release(id)
}
window.addEventListener('blur',releaseAll)
window.addEventListener('pagehide',releaseAll)
document.addEventListener('visibilitychange',()=>{if(document.hidden)releaseAll()})
new TumbleBridge({module,master,bank},paint)
