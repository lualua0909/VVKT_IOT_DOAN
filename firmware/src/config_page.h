// Trang cấu hình, phục vụ ngay từ ESP32 nên không dùng thư viện ngoài (lúc cài Wi-Fi chưa có internet).
#pragma once
#include <pgmspace.h>

static const char CONFIG_PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="vi"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<link rel="icon" href="data:,"><title>Cấu hình robot</title><style>
:root{color-scheme:light dark;--bg:#f4f6fa;--card:#fff;--fg:#141b2b;--mut:#5b6780;--line:#c9d1e0;--pri:#1f5fe0;--err:#c0233a;--ok:#0b7a45}
@media(prefers-color-scheme:dark){:root{--bg:#0b1220;--card:#162038;--fg:#f2f5fa;--mut:#9db0cc;--line:#34435f;--pri:#4d88ff;--err:#ff7a88;--ok:#3ddc8d}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:16px/1.5 system-ui,sans-serif}
main{max-width:560px;margin:0 auto;padding:20px 16px 48px}h1{font-size:24px;margin:0 0 16px}h2{font-size:18px;margin:0 0 12px}
section{background:var(--card);border-radius:14px;padding:16px;margin-bottom:16px}
label{display:block;margin:12px 0 4px;font-weight:600}small,.mut{color:var(--mut)}
input,select{width:100%;padding:11px;border:1px solid var(--line);border-radius:9px;background:transparent;color:inherit;font:inherit}
select option{color:#141b2b;background:#fff}
button{padding:12px 16px;border:0;border-radius:9px;background:var(--pri);color:#fff;font:inherit;font-weight:600;cursor:pointer}
button.alt{background:transparent;color:inherit;border:1px solid var(--line)}button:disabled{opacity:.5}
:focus-visible{outline:3px solid var(--pri);outline-offset:2px}
.row{display:flex;gap:8px;align-items:center;justify-content:space-between;padding:8px 0;border-top:1px solid var(--line)}
.chk{display:flex;gap:8px;align-items:center;font-weight:400}.chk input{width:auto}#msg{min-height:24px;margin:12px 0;font-weight:600}
</style></head><body><main><h1>Cấu hình robot</h1>
<form id="f">
<section><h2>Wi-Fi</h2>
<button type="button" class="alt" id="wscan">Quét Wi-Fi</button><div id="wlist" style="margin-top:8px"></div>
<label for="ssid">Tên Wi-Fi (chỉ 2,4 GHz)</label><input id="ssid" required maxlength="32" autocomplete="off">
<small>Chọn trong danh sách trên hoặc gõ tay nếu Wi-Fi bị ẩn.</small>
<label for="pass">Mật khẩu</label><input id="pass" type="password" maxlength="63" autocomplete="new-password">
<label class="chk"><input id="openWifi" type="checkbox">Wi-Fi không có mật khẩu</label></section>
<section><h2>AI</h2>
<label for="server">Địa chỉ server AI</label><input id="server" placeholder="để trống = tự tìm, hoặc 192.168.1.10:8000" autocomplete="off">
<small>Để trống thì robot tự tìm máy chạy server trong cùng Wi-Fi (chạy server với --lan). Chỉ để trống ở Wi-Fi tin cậy: máy nào trong mạng giả làm server cũng nhận được API key. Đổi địa chỉ thì phải nhập lại API key.</small>
<label for="model">Model</label><select id="model">
<option value="openrouter/free">OpenRouter Free (miễn phí, tự chọn model)</option>
<option value="meta/muse-ember-1.1:free">Muse Ember 1.1 (miễn phí, nhanh nhất)</option>
<option value="nvidia/nemotron-3.5-super-vl:free">Nemotron 3.5 Super (miễn phí)</option></select>
<label for="apiKey">OpenRouter API key</label><input id="apiKey" type="password" maxlength="200" autocomplete="off">
<small id="keyInfo"></small>
<label class="chk"><input id="clearKey" type="checkbox">Xoá key đã lưu</label></section>
<section><h2>Robot</h2>
<label for="name">Tên robot</label><input id="name" required maxlength="30">
<label for="voice">Giọng đọc</label><select id="voice"><option value="vi-VN-HoaiMyNeural">Hoài My (nữ)</option>
<option value="vi-VN-NamMinhNeural">Nam Minh (nam)</option><option value="Linh">Linh (nữ, không cần mạng, server phải là máy Mac)</option></select>
<label for="touchFlip">Chiều cảm ứng</label><select id="touchFlip"><option value="0">Mặc định</option><option value="1">Lật ngang</option>
<option value="2">Lật dọc</option><option value="3">Lật cả hai</option></select><small>Chỉ đổi khi bấm nút này lại nhận nút khác.</small></section>
<div id="msg" role="status"></div><button id="save">Lưu cấu hình</button></form>
<section style="margin-top:24px"><h2>Loa và mic Bluetooth</h2><p id="btInfo" class="mut">Đang tải...</p>
<div id="btUi" hidden><button type="button" class="alt" id="scan">Tìm thiết bị</button> <button type="button" class="alt" id="forget" hidden>Quên thiết bị</button><div id="list" style="margin-top:12px"></div></div></section>
</main><script>
const $=i=>document.getElementById(i),fields=['ssid','server','model','name','voice','touchFlip'];
async function api(path,body){const r=await fetch(path,body?{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)}:{});
const d=await r.json();if(!r.ok)throw Error(d.error||'Lỗi '+r.status);return d}
function say(t,ok){$('msg').textContent=t;$('msg').style.color=ok?'var(--ok)':'var(--err)'}
async function load(){const c=await api('/api/config');fields.forEach(k=>$(k).value=c[k]);
$('pass').placeholder=c.hasPass?'Đã lưu, để trống nếu không đổi':'';
$('keyInfo').textContent=c.keyTail?'Đã lưu key có đuôi '+c.keyTail+'. Để trống nếu không đổi.':'Chưa lưu key. Để trống nếu server đã có key riêng.'}
$('f').onsubmit=async e=>{e.preventDefault();$('save').disabled=true;say('Đang lưu...',1);
const b=Object.fromEntries(fields.map(k=>[k,$(k).value]));b.touchFlip=+b.touchFlip;b.pass=$('pass').value;b.apiKey=$('apiKey').value;b.openWifi=$('openWifi').checked;b.clearKey=$('clearKey').checked;
try{const r=await api('/api/config',b);$('apiKey').value=$('pass').value='';$('clearKey').checked=$('openWifi').checked=false;
if(r.restart)say('Đã lưu. Robot đang khởi động lại để vào Wi-Fi mới, xem địa chỉ mới trên màn hình robot.',1);else{say('Đã lưu.',1);await load()}}
catch(x){say(x.message)}$('save').disabled=false};
const states={off:'Chưa chọn thiết bị.',connecting:'Đang kết nối ',connected:'Đã kết nối '};let timer;
function showBt(b){clearTimeout(timer);$('btUi').hidden=!b.supported;
$('btInfo').textContent=b.supported?states[b.state]+(b.state=='off'?'':b.saved||''):'Bản này không dùng Bluetooth. Mic và loa là trình duyệt đang mở trang của server AI.';
$('forget').hidden=b.state=='off';$('scan').disabled=b.scanning;$('scan').textContent=b.scanning?'Đang tìm...':'Tìm thiết bị';
$('list').replaceChildren(...b.devices.map(d=>{const r=document.createElement('div'),n=document.createElement('span'),a=document.createElement('button');
r.className='row';n.textContent=d.name||d.addr;a.type='button';a.textContent='Kết nối';a.onclick=()=>bt({action:'connect',addr:d.addr,name:d.name||d.addr});r.append(n,a);return r}));
if(b.scanning||b.state=='connecting')timer=setTimeout(bt,2000)}
async function bt(b){try{showBt(await api('/api/bt',b))}catch(x){$('btInfo').textContent=x.message}}
$('scan').onclick=()=>bt({action:'scan'});$('forget').onclick=()=>bt({action:'forget'});
let wtimer;
function showWifi(w){clearTimeout(wtimer);$('wscan').disabled=w.scanning;$('wscan').textContent=w.scanning?'Đang quét...':'Quét Wi-Fi';
const best={};w.networks.forEach(n=>{if(!best[n.ssid]||best[n.ssid].rssi<n.rssi)best[n.ssid]=n});
$('wlist').replaceChildren(...Object.values(best).sort((a,b)=>b.rssi-a.rssi).map(n=>{const r=document.createElement('div'),s=document.createElement('span'),a=document.createElement('button');
r.className='row';s.textContent=n.ssid+(n.open?' (không mật khẩu)':'')+' · '+(n.rssi>-60?'mạnh':n.rssi>-75?'vừa':'yếu');a.type='button';a.className='alt';a.textContent='Chọn';
a.onclick=()=>{$('ssid').value=n.ssid;$('openWifi').checked=n.open;if(!n.open)$('pass').focus()};r.append(s,a);return r}));
if(w.scanning)wtimer=setTimeout(wifi,1500)}
async function wifi(b){try{showWifi(await api('/api/wifi',b))}catch(x){say(x.message)}}
$('wscan').onclick=()=>wifi({});
load().catch(x=>say(x.message)).then(()=>{bt();wifi({})});
</script></body></html>)HTML";
