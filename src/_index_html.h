#pragma once
#include <pgmspace.h>

// AUTO-GENERATED from web/index.html by tools/embed_html.py - do not edit.
static const char INDEX_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Crafts&amp;Co 4777 · Printer</title>
<style>
:root{
  --bg:#0b0f17; --card:#141b2b; --card2:#182134; --line:#26304a;
  --fg:#eef2fa; --mut:#93a0b8; --acc1:#6366f1; --acc2:#22d3ee;
  --ok:#34d399; --warn:#fbbf24; --bad:#f87171; --paper:#f6f4ee;
}
*{box-sizing:border-box}
html{-webkit-text-size-adjust:100%}
body{
  margin:0;padding:18px 16px 40px;color:var(--fg);
  font:15px/1.55 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;
  background:
    radial-gradient(1100px 500px at 15% -10%, #1c2a52 0%, transparent 55%),
    radial-gradient(900px 500px at 105% 5%, #123047 0%, transparent 50%),
    var(--bg);
  min-height:100vh;
}
.wrap{max-width:680px;margin:0 auto}

/* ── header ─────────────────────────────────────────────── */
header{display:flex;align-items:center;gap:12px;margin-bottom:16px}
.logo{width:44px;height:44px;border-radius:14px;display:grid;place-items:center;
  font-size:22px;background:linear-gradient(135deg,var(--acc1),var(--acc2));
  box-shadow:0 6px 18px rgba(99,102,241,.35)}
header h1{font-size:19px;margin:0;letter-spacing:.2px}
header p{margin:0;font-size:12px;color:var(--mut)}
header .chip{margin-left:auto}

/* ── chips / tiles ──────────────────────────────────────── */
.chip{display:inline-flex;align-items:center;gap:7px;padding:5px 12px;
  border-radius:99px;background:var(--card);border:1px solid var(--line);
  font-size:12.5px;color:var(--mut)}
.dot{width:8px;height:8px;border-radius:50%;background:var(--bad);flex:none}
.dot.ok{background:var(--ok);box-shadow:0 0 8px var(--ok)}
.dot.ok.pulse{animation:pulse 2s infinite}
@keyframes pulse{0%,100%{box-shadow:0 0 0 0 rgba(52,211,153,.5)}
  50%{box-shadow:0 0 0 5px rgba(52,211,153,0)}}
.tiles{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:10px}
.tile{background:linear-gradient(180deg,var(--card2),var(--card));
  border:1px solid var(--line);border-radius:14px;padding:12px 14px}
.tile .k{font-size:11.5px;text-transform:uppercase;letter-spacing:.8px;color:var(--mut)}
.tile .v{font-size:17px;font-weight:650;margin-top:3px}
.tile .v.small{font-size:13px;font-weight:500}
.mini{height:6px;border-radius:99px;background:#0d1220;overflow:hidden;margin-top:8px}
.mini>i{display:block;height:100%;border-radius:99px;
  background:linear-gradient(90deg,var(--acc1),var(--acc2));width:0%;transition:width .4s}

/* ── cards ──────────────────────────────────────────────── */
.card{background:linear-gradient(180deg,var(--card2),var(--card));
  border:1px solid var(--line);border-radius:16px;padding:18px;
  margin-bottom:16px;box-shadow:0 10px 30px rgba(0,0,0,.28)}
.card h2{margin:0 0 4px;font-size:16px}
.card .sub{margin:0 0 14px;font-size:12.5px;color:var(--mut)}

/* ── inputs ─────────────────────────────────────────────── */
textarea,input[type=text],input[type=password],select{
  width:100%;background:#0d1220;color:var(--fg);border:1px solid var(--line);
  border-radius:10px;padding:10px 12px;font:inherit;outline:none}
textarea{min-height:76px;resize:vertical;line-height:1.45}
textarea:focus,input:focus,select:focus{border-color:var(--acc1)}
label{font-size:12px;color:var(--mut);display:block;margin-bottom:4px}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:12px}
.grid3{display:grid;grid-template-columns:1fr 1fr 1fr;gap:12px}
.row{display:flex;gap:10px;flex-wrap:wrap;align-items:center;margin-top:14px}
.check{display:inline-flex;align-items:center;gap:6px;color:var(--fg);font-size:13.5px;
  cursor:pointer;user-select:none}
.check input{accent-color:var(--acc1)}

/* ── buttons ────────────────────────────────────────────── */
button{font:inherit;font-weight:600;color:#fff;cursor:pointer;border:0;
  border-radius:10px;padding:10px 20px;
  background:linear-gradient(135deg,var(--acc1),var(--acc2));
  box-shadow:0 4px 14px rgba(99,102,241,.3);transition:transform .1s,filter .15s}
button:hover{filter:brightness(1.12)}
button:active{transform:scale(.97)}
button.ghost{background:transparent;border:1px solid var(--line);
  color:var(--fg);box-shadow:none}
button.ghost:hover{border-color:var(--acc1)}
button:disabled{opacity:.45;cursor:not-allowed;filter:none}

/* ── paper preview ──────────────────────────────────────── */
.paper{background:var(--paper);border-radius:12px;padding:14px;margin-top:14px;
  box-shadow:0 6px 20px rgba(0,0,0,.35), inset 0 0 40px rgba(0,0,0,.05)}
.paper canvas{width:100%;display:block;image-rendering:pixelated}
.paper .empty{color:#9a948a;font-size:13px;text-align:center;padding:26px 0}
.dim{font-size:12px;color:var(--mut);margin-top:8px}

/* ── dropzone ───────────────────────────────────────────── */
.drop{border:2px dashed var(--line);border-radius:12px;padding:26px 14px;
  text-align:center;color:var(--mut);cursor:pointer;transition:.15s}
.drop.over{border-color:var(--acc2);background:rgba(34,211,238,.07);color:var(--fg)}
.drop b{color:var(--fg)}
.drop input{display:none}

/* ── segmented control ──────────────────────────────────── */
.seg{display:inline-flex;background:#0d1220;border:1px solid var(--line);
  border-radius:10px;overflow:hidden}
.seg input{display:none}
.seg label{padding:8px 16px;font-size:13px;color:var(--mut);cursor:pointer;
  margin:0;border-right:1px solid var(--line)}
.seg label:last-child{border-right:0}
.seg input:checked+label{background:linear-gradient(135deg,var(--acc1),var(--acc2));
  color:#fff;font-weight:600}

/* ── details / footer ───────────────────────────────────── */
details{border:1px solid var(--line);border-radius:16px;overflow:hidden;
  background:var(--card);margin-bottom:16px}
summary{cursor:pointer;padding:14px 18px;font-weight:600;color:var(--mut);
  list-style:none;user-select:none}
summary::before{content:"▸ ";color:var(--acc2)}
details[open] summary::before{content:"▾ "}
details .inner{padding:0 18px 16px}
.kv{display:flex;justify-content:space-between;gap:10px;padding:6px 0;
  border-bottom:1px dashed var(--line);font-size:13px}
.kv span:first-child{color:var(--mut)}
.kv code{background:#0d1220;padding:2px 8px;border-radius:6px;font-size:12px}

/* ── toasts ─────────────────────────────────────────────── */
#toasts{position:fixed;left:50%;bottom:22px;transform:translateX(-50%);
  display:flex;flex-direction:column;gap:8px;z-index:9;width:min(92vw,420px)}
.toast{padding:11px 16px;border-radius:12px;font-size:14px;font-weight:500;
  color:#fff;animation:up .25s;box-shadow:0 8px 24px rgba(0,0,0,.4)}
.toast.ok{background:#0f7a55}.toast.err{background:#a33}
@keyframes up{from{opacity:0;transform:translateY(10px)}to{opacity:1}}
</style>
</head>
<body>
<div class="wrap">

  <header>
    <div class="logo">🖨️</div>
    <div>
      <h1>Crafts&amp;Co 4777</h1>
      <p>Thermal print studio · ESP32</p>
    </div>
    <span class="chip"><span class="dot" id="dot"></span><span id="connTxt">connecting…</span></span>
  </header>

  <div class="tiles">
    <div class="tile">
      <div class="k">Battery</div>
      <div class="v" id="batt">–</div>
      <div class="mini"><i id="battBar"></i></div>
    </div>
    <div class="tile">
      <div class="k">Paper</div>
      <div class="v" id="paper">–</div>
      <div class="mini"><i id="paperBar" style="background:var(--ok)"></i></div>
    </div>
    <div class="tile">
      <div class="k">Print job</div>
      <div class="v small" id="job">idle</div>
      <div class="mini"><i id="jobBar"></i></div>
    </div>
  </div>

  <div class="card" style="margin-top:16px">
    <h2>Printer</h2>
    <p class="sub" id="err" style="color:var(--bad);display:none"></p>
    <div class="kv"><span>Model</span><b id="model">–</b></div>
    <div class="kv"><span>Firmware</span><b id="fw">–</b></div>
    <div class="kv"><span>Serial</span><b id="serial">–</b></div>
    <div class="kv"><span>IP</span><b id="ip">–</b></div>
  </div>

  <div class="card">
    <h2>✏️ Text</h2>
    <p class="sub">Rendered by your browser with real fonts — what you preview is what prints.</p>
    <textarea id="txt">Hello from the ESP32!</textarea>
    <div class="grid3" style="margin-top:12px">
      <div><label>Font</label>
        <select id="font">
          <option value="sans-serif">Sans (system)</option>
          <option value="serif">Serif</option>
          <option value="monospace">Monospace</option>
          <option value="cursive">Cursive</option>
          <option value="fantasy">Fantasy</option>
        </select>
      </div>
      <div><label>Size <span id="sizev">36</span>px</label>
        <input type="range" id="size" min="10" max="72" value="36" style="width:100%;accent-color:var(--acc1)">
      </div>
      <div>
        <label>&nbsp;</label>
        <div class="row" style="margin-top:0">
          <label class="check"><input type="checkbox" id="bold"> Bold</label>
          <label class="check"><input type="checkbox" id="invT"> Invert</label>
        </div>
      </div>
    </div>
    <div class="row">
      <button class="ghost" onclick="previewText()">Preview</button>
      <button onclick="printText()">🖨️ Print text</button>
    </div>
    <div class="paper"><canvas id="cvT" width="384" height="10"></canvas></div>
    <div class="dim" id="dimT">&nbsp;</div>
  </div>

  <div class="card">
    <h2>🖼️ Image</h2>
    <p class="sub">Upload a photo or graphic — it is scaled to 384 px and converted to 1-bit.</p>
    <div class="drop" id="drop">
      <b>Drop an image here</b> or click to browse<br>
      <span style="font-size:12px">PNG · JPG · WebP — preview included</span>
      <input type="file" id="img" accept="image/*">
    </div>
    <div class="row">
      <label style="margin:0">Mode</label>
      <select id="mode" style="width:auto">
        <option value="floyd">Floyd–Steinberg dither</option>
        <option value="bayer">Bayer dither</option>
        <option value="thresh">Threshold</option>
      </select>
      <label style="margin:0">Threshold</label>
      <input type="range" id="thr" min="1" max="254" value="128" style="width:100px;accent-color:var(--acc1)">
      <label class="check"><input type="checkbox" id="invI"> Invert</label>
    </div>
    <div class="row">
      <button class="ghost" onclick="previewImage()">Preview</button>
      <button onclick="printImage()">🖨️ Print image</button>
    </div>
    <div class="paper"><canvas id="cvI" width="384" height="10"></canvas>
      <div class="empty" id="cvIempty" style="background:var(--paper)">no image yet</div></div>
    <div class="dim" id="dimI">&nbsp;</div>
  </div>

  <div class="card">
    <h2>⚙️ Settings</h2>
    <div class="row" style="margin-top:0">
      <label style="margin:0">Density</label>
      <div class="seg" id="dens">
        <input type="radio" name="d" value="0" id="d0"><label for="d0">light</label>
        <input type="radio" name="d" value="1" id="d1" checked><label for="d1">normal</label>
        <input type="radio" name="d" value="2" id="d2"><label for="d2">dark</label>
      </div>
    </div>
    <details style="margin-top:14px;border:0;background:transparent;padding:0">
      <summary style="padding:8px 0">WiFi</summary>
      <div class="grid" style="margin-top:6px">
        <input type="text" id="ssid" placeholder="SSID">
        <input type="password" id="pass" placeholder="password">
      </div>
      <div class="row">
        <button class="ghost" onclick="setWifi()">Join network</button>
        <span class="dim">Without LAN this device runs the open AP <b id="apname">ESP32-4777</b>.</span>
      </div>
    </details>
  </div>

  <details>
    <summary>HTTP API</summary>
    <div class="inner">
      <div class="kv"><span>Status</span><code>GET /api/status</code></div>
      <div class="kv"><span>Print text (5×7 font)</span><code>POST /api/print/text?text=…&amp;scale=1..5</code></div>
      <div class="kv"><span>Print raster</span><code>POST /api/print/image + X-Width/X-Height</code></div>
      <div class="kv"><span>Set WiFi</span><code>POST /api/wifi?ssid=…&amp;pass=…</code></div>
    </div>
  </details>

</div>
<div id="toasts"></div>

<script>
const W=384, MAXH=1000;
const $=id=>document.getElementById(id);
const BAYER=[[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]];

function toast(msg,ok=true){
  const t=document.createElement('div');
  t.className='toast '+(ok?'ok':'err');
  t.textContent=msg;
  $('toasts').appendChild(t);
  setTimeout(()=>t.remove(),3500);
}

async function poll(){
  try{
    const s=await (await fetch('/api/status')).json();
    $('dot').className='dot'+(s.connected?' ok pulse':'');
    $('connTxt').textContent=s.connected?'connected':'printer not connected';
    $('batt').textContent=s.statusValid?s.battery+' %':'–';
    $('battBar').style.width=(s.statusValid?s.battery:0)+'%';
    const okPaper=s.statusValid&&s.paper;
    $('paper').textContent=s.statusValid?(okPaper?'loaded':'OUT'):'–';
    $('paper').style.color=okPaper?'var(--ok)':(s.statusValid?'var(--bad)':'var(--fg)');
    $('paperBar').style.width=okPaper?'100%':'0%';
    $('paperBar').style.background=okPaper?'var(--ok)':'var(--bad)';
    $('model').textContent=s.model||'–'; $('fw').textContent=s.firmware||'–';
    $('serial').textContent=s.serial||'–';
    $('ip').textContent=s.ip; $('apname').textContent=s.ap;
    let pct=0,txt='idle';
    if(s.printing){pct=s.total?100*s.sent/s.total:0;txt='printing '+Math.round(pct)+' %';}
    else if(s.jobPending){txt='queued — waiting for printer';}
    else if(!s.lastOk){txt='last job failed';}
    $('job').textContent=txt;
    $('jobBar').style.width=pct+'%';
    if(s.error){$('err').textContent='⚠ '+s.error;$('err').style.display='block';}
    else $('err').style.display='none';
  }catch(e){}
}
setInterval(poll,2000); poll();

const density=()=>document.querySelector('input[name=d]:checked').value;

/* ── raster pipeline (mirrors the printer's format) ─────────────────── */
function canvasToRaster(cvs,mode,thr,invert){
  const ctx=cvs.getContext('2d');
  const d=ctx.getImageData(0,0,cvs.width,cvs.height).data;
  const w=cvs.width,h=cvs.height;
  // "ink amount" per pixel: 255 = full black
  const lum=new Float32Array(w*h);
  for(let i=0;i<w*h;i++)lum[i]=255-(0.299*d[i*4]+0.587*d[i*4+1]+0.114*d[i*4+2]);
  if(invert)for(let i=0;i<w*h;i++)lum[i]=255-lum[i];
  const black=new Uint8Array(w*h);
  if(mode==='floyd'){
    for(let y=0;y<h;y++)for(let x=0;x<w;x++){
      const i=y*w+x,v=lum[i];const b=v>=128?255:0;black[i]=b>0?1:0;
      const e=v-b;
      if(x+1<w)lum[i+1]+=e*7/16;
      if(y+1<h){if(x>0)lum[i+w-1]+=e*3/16;lum[i+w]+=e*5/16;if(x+1<w)lum[i+w+1]+=e*1/16;}
    }
  }else if(mode==='bayer'){
    for(let y=0;y<h;y++)for(let x=0;x<w;x++)black[y*w+x]=lum[y*w+x]>BAYER[y%4][x%4]*16+8?1:0;
  }else{
    for(let i=0;i<w*h;i++)black[i]=lum[i]>=thr?1:0;
  }
  const out=new Uint8Array((w/8)*h);
  for(let y=0;y<h;y++)for(let x=0;x<w;x++)
    if(black[y*w+x])out[y*(w/8)+(x>>3)]|=0x80>>(x&7);
  return out;
}

function drawToPaper(cvs,el,hideEmpty){
  const p=$(el);p.width=cvs.width;p.height=cvs.height;
  p.getContext('2d').drawImage(cvs,0,0);
  if(hideEmpty){const e=$(hideEmpty);if(e)e.style.display='none';}
}

async function postRaster(bytes,w,h){
  try{
    const r=await fetch('/api/print/image',{method:'POST',
      headers:{'X-Width':w,'X-Height':h,'X-Density':density()},body:bytes});
    const j=await r.json();
    if(r.ok)toast('Sent to printer — '+w+'×'+h+' px');
    else toast('Print failed: '+(j.error||r.status),false);
  }catch(e){toast('Upload failed: '+e,false);}
}

/* ── text ────────────────────────────────────────────────────────────── */
function renderText(){
  const text=$('txt').value||' ';
  const size=+$('size').value,font=$('font').value,bold=$('bold').checked;
  const c=document.createElement('canvas');let ctx=c.getContext('2d');
  const f=(bold?'bold ':'')+size+'px '+font;
  ctx.font=f;
  const maxW=W-16,lines=[];
  text.split('\n').forEach(par=>{
    let cur='';
    par.split(' ').forEach(word=>{
      const t=cur?cur+' '+word:word;
      if(ctx.measureText(t).width>maxW&&cur){lines.push(cur);cur=word;}else cur=t;
    });
    lines.push(cur||' ');
  });
  const lh=Math.ceil(size*1.3);
  c.width=W;c.height=Math.max(lines.length*lh+16,10);
  ctx=c.getContext('2d');
  ctx.fillStyle='#fff';ctx.fillRect(0,0,c.width,c.height);
  ctx.font=f;ctx.fillStyle='#000';ctx.textBaseline='top';
  lines.forEach((l,i)=>ctx.fillText(l,8,8+i*lh));
  return c;
}
function showText(){
  const c=renderText();
  drawToPaper(c,'cvT');
  $('dimT').textContent=c.width+' × '+c.height+' px';
  return c;
}
function previewText(){showText();}
async function printText(){
  const c=showText();
  if(c.height>MAXH){toast('Text too tall for one page ('+c.height+' rows, max '+MAXH+')',false);return;}
  await postRaster(canvasToRaster(c,'thresh',128,$('invT').checked),c.width,c.height);
}
$('size').oninput=e=>$('sizev').textContent=e.target.value;

/* ── image ───────────────────────────────────────────────────────────── */
async function loadImage(){
  const f=$('img').files[0];
  if(!f){toast('Choose an image first',false);return null;}
  const img=await createImageBitmap(f);
  const h=Math.max(1,Math.round(img.height*W/img.width));
  if(h>MAXH){toast('Image too tall after scaling ('+h+' rows, max '+MAXH+')',false);return null;}
  const c=document.createElement('canvas');c.width=W;c.height=h;
  const ctx=c.getContext('2d');
  ctx.fillStyle='#fff';ctx.fillRect(0,0,W,h);
  ctx.imageSmoothingEnabled=true;ctx.imageSmoothingQuality='high';
  ctx.drawImage(img,0,0,W,h);
  return c;
}
async function showImage(){
  const c=await loadImage();if(!c)return null;
  const raster=canvasToRaster(c,$('mode').value,+$('thr').value,$('invI').checked);
  const p=$('cvI');p.width=W;p.height=c.height;
  const ctx=p.getContext('2d');
  const im=ctx.createImageData(W,c.height);
  for(let i=0;i<W*c.height;i++){
    const v=raster[i>>3]>>(7-(i&7))&1?0:255;
    im.data[i*4]=im.data[i*4+1]=im.data[i*4+2]=v;im.data[i*4+3]=255;
  }
  ctx.putImageData(im,0,0);
  $('cvIempty').style.display='none';
  $('dimI').textContent=W+' × '+c.height+' px · '+(raster.length/1024).toFixed(1)+' KB raster';
  return c;
}
function previewImage(){showImage();}
async function printImage(){
  const c=await showImage();if(!c)return;
  await postRaster(canvasToRaster(c,$('mode').value,+$('thr').value,$('invI').checked),W,c.height);
}

/* drag & drop */
const drop=$('drop');
drop.onclick=()=>$('img').click();
$('img').onchange=()=>showImage();
['dragover','dragenter'].forEach(ev=>drop.addEventListener(ev,e=>{
  e.preventDefault();drop.classList.add('over');}));
['dragleave','drop'].forEach(ev=>drop.addEventListener(ev,e=>{
  e.preventDefault();drop.classList.remove('over');}));
drop.addEventListener('drop',e=>{
  if(e.dataTransfer.files.length){$('img').files=e.dataTransfer.files;showImage();}
});

/* wifi */
async function setWifi(){
  const r=await fetch('/api/wifi',{method:'POST',
    headers:{'Content-Type':'application/x-www-form-urlencoded'},
    body:'ssid='+encodeURIComponent($('ssid').value)+'&pass='+encodeURIComponent($('pass').value)});
  const j=await r.json();
  if(j.ok)toast('Joining "'+$('ssid').value+'" — the printer will change IP');
  else toast(j.error||'failed',false);
}
</script>
</body>
</html>
)HTML";
