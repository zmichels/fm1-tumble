/* SPDX-License-Identifier: MPL-2.0 */
// The UI preview and the audio thread initialize the same fm1-base program.
// Inputs reach the C app only through the simulator's public panel API.
class TumbleBridge {
  constructor({module, master, bank},publish){
    const stub=()=>0
    const e=this.e=new WebAssembly.Instance(module,{wasi_snapshot_preview1:{clock_time_get:stub,fd_write:stub}}).exports
    this.publish=publish
    e._initialize()
    const mem=e.memory.buffer
    // Only the groove bank belongs to this page. Load before app_init on both
    // the preview and the playing instance. The firmware validates the bytes.
    this.obj=2
    if(bank){
      if(bank.length>e.web_store_max()||this.obj>=e.web_nobj())throw Error('Invalid bank size')
      new Uint8Array(mem,e.web_store(this.obj),bank.length).set(bank)
      e.web_store_set_len(this.obj,bank.length)
    }
    this.writes=e.web_store_writes()
    e.web_master(master)
    e.web_boot()
    for(let i=0;i<8;i++)e.web_render(512)
    this.l=new Float32Array(mem,e.web_out_l(),128)
    this.r=new Float32Array(mem,e.web_out_r(),128)
    this.lcd=new Uint16Array(mem,e.web_fb(),57600)
    this.frames=0
    this.changed=-1
    this.buttons=new Float64Array(14)
    this.taps=new Int32Array(14)
    this.heldButtons=0
    this.holds=new Float64Array(27)
    this.keys=0
    this.release=0
    this.report()
  }
  report(){
    const e=this.e
    const writes=e.web_store_writes()
    if(e.web_blits()===this.changed&&writes===this.writes)return
    this.changed=e.web_blits()
    const pixels=this.lcd.slice()
    let bank
    if(writes!==this.writes){
      this.writes=writes
      const n=e.web_store_len(this.obj)
      if(n>0)bank=new Uint8Array(e.memory.buffer,e.web_store(this.obj),n).slice()
    }
    this.publish({pixels,bank,info:new Int32Array(e.memory.buffer,e.tumble_info(),21).slice(),
      lights:[e.web_lit_buttons(),e.web_lit_keys(),e.web_dim_buttons(),e.web_dim_keys()]},[pixels.buffer])
  }
  event([kind,id,a,b]){
    const e=this.e
    if(kind==='enc')e.web_enc(id,a)
    if(kind==='master')e.web_master(id)
    if(kind==='tap')this.taps[id]++
    if(kind==='button'){
      // Keep even a quick click down long enough for the panel to scan.
      // A sustained press goes straight to the firmware's own hold detector.
      if(a){
        this.heldButtons|=1<<id
        this.buttons[id]=this.frames+2688
      }else this.heldButtons&=~(1<<id)
    }
    if(kind==='key'){
      const bit=1<<id
      if(a){
        if(!(this.keys&bit))this.holds[id]=this.frames+2048
        this.keys|=bit
        this.release&=~bit
        e.web_key(id,a,b)
      }else this.release|=bit
    }
  }
  tick(left,right,start){
    const e=this.e
    let mask=this.heldButtons
    for(let i=0;i<14;i++){
      // Button presses and gaps each have to cross a 16 ms panel scan.
      if(this.taps[i]&&this.frames>=this.buttons[i]){
        this.buttons[i]=this.frames+2688
        this.taps[i]--
      }
      if(this.frames+1024<this.buttons[i])mask|=1<<i
    }
    e.web_buttons(mask)
    if(this.release)for(let i=0;i<27;i++){
      const bit=1<<i
      if((this.release&bit)&&this.frames>=this.holds[i]){
        e.web_key(i,0,0)
        this.keys&=~bit
        this.release&=~bit
      }
    }
    e.web_render(128)
    left.set(this.l,start)
    right.set(this.r,start)
    this.frames+=128
    if(!(this.frames%1024))this.report()
  }
}
const workletCode=TumbleBridge.toString()+`
class Renderer extends AudioWorkletProcessor{
  constructor(options){
    super()
    this.bridge=new TumbleBridge(options.processorOptions,(m,t)=>this.port.postMessage(m,t))
    this.port.onmessage=e=>this.bridge.event(e.data)
  }
  process(inputs,outputs){
    const [l,r]=outputs[0]
    for(let i=0;i<l.length;i+=128)this.bridge.tick(l,r,i)
    return true
  }
}
registerProcessor("tumble-panel",Renderer)`
const module=new WebAssembly.Module(Uint8Array.from(atob("__WASM__"),v=>v.charCodeAt(0)))
const $=id=>document.getElementById(id), clamp=(x,min,max)=>Math.min(max,Math.max(min,x))
let master=2350,context,node,sendEvent,queued=[],loading=false
function warn(message){$('warning').hidden=false;$('warning').textContent=message}
// Storage is only available on the main thread. Never overwrite a damaged
// bank, or a different tab's newer copy, with the in-memory fallback.
const bankKey='tumble.fm1.grooves.v1'
let bank,bankText,sessionOnly=false
function temporary(reason){
  sessionOnly=true
  warn(reason+' New saves to Snapshot and slots will only last until this page closes or reloads.')
}
try{
  bankText=localStorage.getItem(bankKey)
  if(bankText!==null){
    if(!bankText.length||bankText.length>5120)throw Error()
    bank=Uint8Array.from(atob(bankText),c=>c.charCodeAt(0))
    if(!bank.length||bank.length>3840)throw Error()
  }
}catch{
  bank=undefined
  temporary(bankText===undefined?'Browser storage is unavailable.':'The saved groove bank could not be read. It has been left untouched.')
}
function keepBank(bytes){
  bank=bytes
  if(sessionOnly)return
  try{
    if(localStorage.getItem(bankKey)!==bankText){
      temporary('The groove bank changed in another tab. Reload to use that copy.')
      return
    }
    const text=btoa(String.fromCharCode(...bytes))
    localStorage.setItem(bankKey,text)
    bankText=text
  }catch{
    temporary('The browser could not save to local storage.')
  }
}
function dispatch(...event){
  if(sendEvent)sendEvent(event)
  else queued.push(event)
  if(!context)startAudio()
  else if(context.state!=='running')context.resume().catch(()=>{})
}
async function startAudio(){
  if(loading)return
  loading=true
  try{
    context=new AudioContext({sampleRate:44100,latencyHint:'interactive'})
    const ready=context.resume()
    const options={module,master,bank}
    if(context.sampleRate!==44100)throw Error('Select 44.1 kHz output or try Chrome.')
    try{
      if(!context.audioWorklet)throw Error()
      const url=URL.createObjectURL(new Blob([workletCode],{type:'text/javascript'}))
      try{await context.audioWorklet.addModule(url)}finally{URL.revokeObjectURL(url)}
      node=new AudioWorkletNode(context,'tumble-panel',{numberOfInputs:0,numberOfOutputs:1,outputChannelCount:[2],processorOptions:options})
      node.onprocessorerror=()=>warn('Audio stopped. Reload this page to restart the synth.')
      node.port.onmessage=event=>paint(event.data)
      sendEvent=ev=>node.port.postMessage(ev)
    }catch{
      // An offline browser that disallows blob worklets can still drive the same app.
      node=context.createScriptProcessor(1024,0,2)
      const engine=new TumbleBridge(options,paint)
      node.onaudioprocess=({outputBuffer:b})=>{
        for(let i=0;i<b.length;i+=128)engine.tick(b.getChannelData(0),b.getChannelData(1),i)
      }
      sendEvent=ev=>engine.event(ev)
    }
    node.connect(context.destination)
    queued.forEach(sendEvent);queued=[]
    await ready
  }catch(err){
    warn('Audio could not start. Try the latest Chrome with sound enabled. '+err.message)
    loading=false;context=null;sendEvent=null
  }
}
