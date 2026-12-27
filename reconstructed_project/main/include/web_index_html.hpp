// Extracted verbatim from the firmware image at file offset 0x24ef4 (VMA 0x3c0f4ef4).
// The original root handler sends 25496 bytes including a trailing NUL; that NUL is omitted here.
#pragma once

namespace sw3566 {
inline constexpr char kIndexHtml[] = R"SW3566UI(<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="color-scheme" content="light dark">
<title>140W全协议快充电源开源版</title>
<style>
:root{color-scheme:light;--bg:#f5f7fa;--surface:#fff;--surface-alt:#f0f3f8;--line:#e8ecf0;--text:#1a2c3e;--muted:#8a9aa8;--primary:#1a2c3e;--primary-hover:#2d3e50;--primary-text:#fff;--accent:#2e7d72;--success-bg:#e6f7e6;--success:#2e7d32;--warning-bg:#fff7e6;--warning:#8a5b00;--danger-bg:#fde8e8;--danger:#c62828;--shadow:0 2px 8px rgba(0,0,0,.05)}
:root[data-mode=dark]{color-scheme:dark;--bg:#111820;--surface:#1a2530;--surface-alt:#22313e;--line:#304252;--text:#edf3f7;--muted:#9fb0bd;--primary:#d8e6ee;--primary-hover:#fff;--primary-text:#12202a;--accent:#54c8b5;--success-bg:#183c32;--success:#72d69c;--warning-bg:#3b321d;--warning:#ffd078;--danger-bg:#42252a;--danger:#ff9ba5;--shadow:0 2px 12px rgba(0,0,0,.22)}
*{box-sizing:border-box}body{margin:0;min-height:100vh;background:var(--bg);color:var(--text);font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Arial,sans-serif;font-size:14px;transition:background .2s,color .2s}.shell{width:min(100%,1040px);margin:auto;padding:10px 20px 28px}.topbar{min-height:58px;display:flex;align-items:center;justify-content:space-between;gap:16px;padding:0 4px 10px;border-bottom:1px solid var(--line);margin-bottom:18px}.brand h1{margin:0;font-size:20px;font-weight:600;letter-spacing:0}.state{display:block;color:var(--muted);font-size:12px;margin-top:4px}.icon-button{width:40px;height:40px;padding:0;border:1px solid var(--line);border-radius:10px;background:var(--surface);color:var(--text);font-size:19px;box-shadow:var(--shadow)}main{display:grid;gap:16px}.panel,.metrics{background:var(--surface);border:1px solid var(--line);border-radius:16px;box-shadow:var(--shadow)}.panel{padding:22px 20px}.panel-title{display:flex;align-items:center;justify-content:space-between;gap:12px;margin-bottom:16px;padding-bottom:12px;border-bottom:1px solid var(--line)}h2{margin:0;color:var(--text);font-size:16px;font-weight:600;letter-spacing:0}.badge{font-size:12px;padding:4px 10px;border-radius:999px;background:var(--success-bg);color:var(--success)}.badge.offline{background:var(--danger-bg);color:var(--danger)}.hint{color:var(--muted);font-size:12px;line-height:1.6}.code{padding:11px 14px;border-radius:10px;background:var(--surface-alt);font:600 15px ui-monospace,SFMono-Regular,Menlo,monospace;text-align:center;word-break:break-all}.details{display:grid;gap:10px;margin:14px 0}.detail{display:grid;grid-template-columns:90px minmax(0,1fr);align-items:center;gap:12px}.detail span{color:var(--muted);font-size:12px}.detail b{overflow-wrap:anywhere}.field-stack{display:grid;gap:10px}.spacer{height:4px}.metrics{display:grid;grid-template-columns:repeat(4,1fr);overflow:hidden}.metric{min-width:0;padding:18px;border-right:1px solid var(--line)}.metric:last-child{border-right:0}.metric span{color:var(--muted);font-size:12px}.metric b{display:block;margin-top:6px;color:var(--accent);font-size:24px;font-weight:600;white-space:nowrap}.grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:16px}.port{border-left:4px solid var(--accent)}.row{display:flex;align-items:center;justify-content:space-between;gap:12px;min-height:42px}.row.wrap{flex-wrap:wrap}.port-value{color:var(--accent);font-size:18px}.notice{display:none;padding:12px 14px;border-radius:10px;background:var(--warning-bg);color:var(--warning);line-height:1.5}.hidden{display:none!important}input,select,button{font:inherit}input[type=text],input[type=password],select{width:100%;min-height:44px;padding:11px 13px;border:1px solid var(--line);border-radius:10px;background:var(--surface);color:var(--text);outline:none;transition:border-color .2s,box-shadow .2s}input:focus,select:focus{border-color:var(--accent);box-shadow:0 0 0 3px color-mix(in srgb,var(--accent) 18%,transparent)}button{min-height:40px;padding:9px 14px;border:0;border-radius:10px;background:var(--primary);color:var(--primary-text);font-weight:600;cursor:pointer;transition:background .2s,transform .1s}button:hover{background:var(--primary-hover)}button:active{transform:translateY(1px)}button.secondary{border:1px solid var(--line);background:var(--surface-alt);color:var(--text)}button:disabled{opacity:.45;cursor:not-allowed}.full{width:100%}
@media(max-width:720px){.shell{padding:8px 12px 22px}.topbar{margin-bottom:12px}.metrics{grid-template-columns:repeat(2,1fr)}.metric:nth-child(2){border-right:0}.metric:nth-child(-n+2){border-bottom:1px solid var(--line)}.grid{grid-template-columns:1fr}.panel{padding:19px 16px}.detail{grid-template-columns:78px minmax(0,1fr)}.metric b{font-size:21px}.row.mobile-stack{align-items:stretch;flex-direction:column}}
@media(max-width:380px){.metrics{grid-template-columns:1fr}.metric{border-right:0;border-bottom:1px solid var(--line)}.metric:nth-child(2){border-bottom:1px solid var(--line)}.metric:last-child{border-bottom:0}}
</style>
<style>
.saved-list{display:grid;gap:8px;margin-top:14px}.saved-network{display:flex;align-items:center;justify-content:space-between;gap:10px;padding:9px 10px;border-radius:10px;background:var(--surface-alt)}.saved-name{min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.forget{flex:0 0 auto;color:var(--danger)!important}
.action-status{display:flex;align-items:flex-start;gap:9px;margin-top:12px;padding:11px 12px;border-radius:10px;background:var(--surface-alt);color:var(--muted);line-height:1.5}.action-status.success{background:var(--success-bg);color:var(--success)}.action-status.warning{background:var(--warning-bg);color:var(--warning)}.action-status.error{background:var(--danger-bg);color:var(--danger)}.spinner{width:15px;height:15px;flex:0 0 15px;margin-top:2px;border:2px solid currentColor;border-right-color:transparent;border-radius:50%;animation:spin .75s linear infinite}@keyframes spin{to{transform:rotate(360deg)}}.copy-list{display:grid;gap:8px;margin:14px 0}.copy-row{display:grid;grid-template-columns:82px minmax(0,1fr) auto;align-items:center;gap:10px;padding:9px 10px;border:1px solid var(--line);border-radius:10px;background:var(--surface-alt)}.copy-label{color:var(--muted);font-size:12px}.copy-value{min-width:0;overflow-wrap:anywhere;font-weight:600}.copy-button{min-height:34px!important;padding:7px 10px!important}.wifi-success{margin-top:12px;padding:12px;border:1px solid color-mix(in srgb,var(--success) 35%,var(--line));border-radius:10px;background:var(--success-bg);color:var(--success);line-height:1.55}.wifi-success strong{display:block;margin-bottom:5px}.wifi-success a{color:inherit;font-weight:600;overflow-wrap:anywhere}.toast{position:fixed;z-index:20;left:50%;bottom:max(18px,env(safe-area-inset-bottom));width:min(calc(100% - 28px),520px);padding:12px 14px;border-radius:12px;background:#1a2c3e;color:#fff;box-shadow:0 8px 28px rgba(0,0,0,.25);line-height:1.45;transform:translate(-50%,18px);opacity:0;pointer-events:none;transition:opacity .2s,transform .2s}.toast.show{transform:translate(-50%,0);opacity:1}.toast.error{background:#a52222}.toast.warning{background:#76510b}
</style>
<style>
/* Reference-project web appearance. Keep both editions visually consistent. */
:root{
 color-scheme:light;
 --bg:#f5f7fa;--surface:#fff;--surface-alt:#f0f3f8;--line:#e8ecf0;
 --text:#1a2c3e;--muted:#8a9aa8;--primary:#1a2c3e;--secondary:#5a6e7c;
 --primary-text:#fff;--accent:#1a2c3e;--success-bg:#e6f7e6;
 --success:#2e7d32;--warning-bg:#fff7e6;--warning:#8a5b00;
 --danger-bg:#fde8e8;--danger:#c62828;--shadow:0 2px 8px rgba(0,0,0,.05)
}
body{display:flex;justify-content:center;align-items:flex-start;padding:10px 20px;background:var(--bg);color:var(--text)}
.shell{width:100%;max-width:680px;margin:0;background:var(--surface);border-radius:16px;box-shadow:var(--shadow);padding:24px 20px}
.topbar{min-height:auto;margin:0 0 20px;padding:0 0 12px;border-bottom:1px solid var(--line)}
.brand h1{font-size:20px;font-weight:500;color:var(--text)}
.state{font-size:12px;color:var(--muted)}
.edition{padding:4px 10px;border-radius:12px;background:#e6f7e6;color:#2e7d32;font-weight:500}
.icon-button{display:inline-flex;align-items:center;justify-content:center;background:var(--surface-alt);color:var(--text)}
main{display:block}.notice{margin:0 0 20px;padding:12px 14px;border:0;border-radius:10px;background:#fff7e6;color:#8a5b00}
.panel,.metrics{background:transparent;border:0;border-radius:0;box-shadow:none}
.panel{margin:0 0 24px!important;padding:0 0 24px;border-bottom:1px solid var(--line)}
.panel:last-child{margin-bottom:0!important;padding-bottom:0;border-bottom:0}
.panel-title{align-items:baseline;margin-bottom:16px;padding:0;border:0}
h2,.panel-title h2{font-size:16px;font-weight:500;color:var(--secondary)}
.hint,label{font-size:12px;color:var(--muted);line-height:1.55}
.code{padding:10px 14px;border-radius:10px;background:var(--surface-alt);color:var(--text);font-size:16px;font-weight:500}
.metrics{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:10px;margin:0 0 24px;overflow:visible}
.metric{padding:14px;border:0!important;border-radius:10px;background:var(--surface-alt)}
.metric span{font-size:12px;color:var(--muted)}.metric b{margin-top:5px;color:var(--accent);font-size:22px;font-weight:500}
.grid{display:grid;grid-template-columns:1fr;gap:0;margin:0}
.port{border-left:0}.port-value{color:var(--accent);font-weight:500}
.badge{padding:4px 10px;border-radius:12px;background:#e6f7e6;color:#2e7d32;font-weight:500}
.badge.offline{background:#fde8e8;color:#c62828}
.row{min-height:36px}.field-stack,.setting-list{gap:12px}.settings-grid{grid-template-columns:1fr;gap:18px}
.theme-picker{grid-template-columns:repeat(2,minmax(0,1fr));gap:8px}
.theme-option,.check,.saved-network{border:1px solid var(--line);background:var(--surface-alt);color:var(--text)}
.theme-option[aria-pressed=true]{border-color:var(--primary);box-shadow:0 0 0 2px color-mix(in srgb,var(--primary) 16%,transparent)}
.switches{grid-template-columns:repeat(2,minmax(0,1fr));gap:8px}
.controls{grid-template-columns:1fr;gap:8px}
input[type=text],input[type=password],select{min-height:44px;padding:12px 14px;border:1px solid var(--line);border-radius:10px;background:var(--surface);color:var(--text);font-size:16px}
input:focus,select:focus{border-color:var(--primary);box-shadow:0 0 0 2px color-mix(in srgb,var(--primary) 16%,transparent)}
input[type=range],input[type=checkbox]{accent-color:#1a2c3e}
button{min-height:44px;padding:12px 14px;border-radius:10px;background:var(--primary);color:var(--primary-text);font-size:15px;font-weight:500}
button:hover{background:var(--primary-hover);filter:none}
button.secondary{border:0;background:#e8ecf0;color:#1a2c3e}
button.secondary:hover{background:#d0d5dd}
button.danger{border:0;background:#fde8e8;color:#c62828}
.saved-list{margin-top:14px}.forget{min-height:34px;padding:7px 10px}
.spacer{display:none}
@media(max-width:520px){
 body{padding:10px}.shell{padding:22px 16px}.brand h1{font-size:18px}
 .metrics{grid-template-columns:1fr}.settings-grid{grid-template-columns:1fr}
 .range-line{grid-template-columns:86px minmax(80px,1fr) 42px}
}
@media(max-width:390px){.theme-picker,.switches{grid-template-columns:1fr}}
@media(max-width:440px){.copy-row{grid-template-columns:1fr auto}.copy-label{grid-column:1/-1}.copy-value{grid-column:1}}
</style>
</head>
<body>
<div class="shell">
 <header class="topbar"><div class="brand"><h1>140W全协议快充电源开源版</h1><span id="connection" class="state">连接中</span></div><button id="modeToggle" class="icon-button" type="button" title="切换亮色或深色模式" aria-label="切换亮色或深色模式">◐</button></header>
 <main>
  <section id="activationPanel" class="panel hidden">
   <div class="panel-title"><h2>设备激活</h2><span class="badge offline">未激活</span></div>
   <p class="hint">请收藏并点赞开源文章，复制设备 ID 获取基础版激活码。</p>
   <div class="copy-list"><div class="copy-row"><span class="copy-label">设备 ID</span><b id="deviceId" class="copy-value">--</b><button class="secondary copy-button" type="button" onclick="copyValue('deviceId','设备 ID')">复制</button></div><div class="copy-row"><span class="copy-label">热点名称</span><b id="apSsid" class="copy-value">--</b><button class="secondary copy-button" type="button" onclick="copyValue('apSsid','热点名称')">复制</button></div><div class="copy-row"><span class="copy-label">热点密码</span><b id="apPassword" class="copy-value">12345678</b><button class="secondary copy-button" type="button" onclick="copyValue('apPassword','热点密码')">复制</button></div><div class="copy-row"><span class="copy-label">访问地址</span><b id="apAddress" class="copy-value">--</b><button class="secondary copy-button" type="button" onclick="copyValue('apAddress','访问地址')">复制</button></div></div>
   <div class="field-stack"><input id="activation" type="text" placeholder="ACTB2-..." autocomplete="off"><button id="activationButton" class="full" type="button" onclick="activate()">提交激活码</button></div><div id="activationStatus" class="action-status hidden" role="status" aria-live="polite"></div>
  </section>
  <div id="dashboard" class="hidden">
   <section class="metrics">
    <div class="metric"><span>输出电压</span><b id="vout">--</b></div><div class="metric"><span>总电流</span><b id="current">--</b></div><div class="metric"><span>输出功率</span><b id="power">--</b></div><div class="metric"><span>累计电量</span><b id="energy">--</b></div>
   </section>
   <div class="spacer"></div>
   <div class="grid">
    <section class="panel port"><div class="panel-title"><h2>PORT A</h2><span class="badge" id="aState">--</span></div><div class="row"><span id="aProtocol" class="hint">--</span><b id="aCurrent" class="port-value">--</b></div></section>
    <section class="panel port"><div class="panel-title"><h2>PORT C</h2><span class="badge" id="cState">--</span></div><div class="row"><span id="cProtocol" class="hint">--</span><b id="cCurrent" class="port-value">--</b></div></section>
   </div>
   <div class="spacer"></div>
   <section class="panel"><div class="panel-title"><h2>Wi-Fi 配置</h2><button id="scanButton" class="secondary" type="button" onclick="scanWifi()">重新扫描</button></div><div class="field-stack"><select id="wifiNetworks" onchange="selectWifi()"><option value="">等待扫描附近 Wi-Fi</option></select><input id="ssid" type="text" placeholder="SSID（也可手动填写隐藏网络）"><input id="wifiPassword" type="password" placeholder="密码"><button id="wifiConnectButton" class="full" type="button" onclick="saveWifi()">连接 Wi-Fi</button></div><div id="wifiStatus" class="action-status hidden" role="status" aria-live="polite"></div><div id="wifiSuccess" class="wifi-success hidden" role="status"></div><div id="savedNetworks" class="saved-list"></div></section>
  </div>
 </main>
</div>
<div id="toast" class="toast" role="status" aria-live="polite"></div>
<script>
let device={},wifiTimer=null,wifiCountdownTimer=null,toastTimer=null;const $=id=>document.getElementById(id),modeKey='sw3566-basic-color-mode';
function preferredMode(){try{const saved=localStorage.getItem(modeKey);if(saved==='light'||saved==='dark')return saved}catch(e){}return matchMedia('(prefers-color-scheme: dark)').matches?'dark':'light'}
function applyMode(mode,save=false){document.documentElement.dataset.mode=mode;$('modeToggle').textContent=mode==='dark'?'☀':'☾';$('modeToggle').title=mode==='dark'?'切换到亮色模式':'切换到深色模式';$('modeToggle').setAttribute('aria-label',$('modeToggle').title);if(save)try{localStorage.setItem(modeKey,mode)}catch(e){}}
applyMode(preferredMode());$('modeToggle').onclick=()=>applyMode(document.documentElement.dataset.mode==='dark'?'light':'dark',true);
async function api(path,options={}){const r=await fetch(path,{headers:{'Content-Type':'application/json'},...options});const data=await r.json();if(!r.ok)throw new Error(data.error||r.statusText);return data}
function showToast(text,type='success',duration=3200){const target=$('toast');clearTimeout(toastTimer);target.textContent=text;target.className='toast '+type+' show';toastTimer=setTimeout(()=>target.classList.remove('show'),duration)}
function setActionStatus(id,text,type='info',busy=false){const target=$(id);target.replaceChildren();target.className='action-status '+type+(text?'':' hidden');target.setAttribute('aria-busy',String(busy));if(!text)return;if(busy){const spinner=document.createElement('span');spinner.className='spinner';spinner.setAttribute('aria-hidden','true');target.appendChild(spinner)}const content=document.createElement('span');content.textContent=text;target.appendChild(content)}
function errorText(code){return({invalid_activation_code:'激活码无效，请检查后重新输入',activation_save_failed:'激活信息保存失败，请重试',wifi_scan_failed:'扫描失败，请稍后重新扫描',wifi_auth_failed:'密码错误，请重新输入',wifi_not_found:'未找到该 Wi-Fi，请靠近路由器后重试',wifi_connection_failed:'连接失败，请检查网络后重试',wifi_save_failed:'已连接，但保存配置失败',connect_failed:'无法开始连接，请稍后重试'})[code]||'操作失败，请重试'}
function fallbackCopy(text){const area=document.createElement('textarea');area.value=text;area.style.position='fixed';area.style.opacity='0';document.body.appendChild(area);area.select();let ok=false;try{ok=document.execCommand('copy')}catch(e){}area.remove();return ok}
async function copyValue(id,label){const text=$(id).textContent.trim();if(!text||text==='--'){showToast(label+'暂不可用','warning');return}let copied=false;try{if(navigator.clipboard&&window.isSecureContext){await navigator.clipboard.writeText(text);copied=true}}catch(e){}if(!copied)copied=fallbackCopy(text);showToast(copied?label+'已复制':'无法自动复制，请长按内容手动复制',copied?'success':'warning',copied?2600:4800)}
function setPort(prefix,port){const state=$(prefix+'State');state.textContent=port.online?'ONLINE':'OFFLINE';state.classList.toggle('offline',!port.online);$(prefix+'Current').textContent=port.current.toFixed(3)+' A';$(prefix+'Protocol').textContent=port.protocol}
async function boot(){try{device=await api('/api/device');$('deviceId').textContent=device.deviceId;$('apSsid').textContent=device.apSsid||'--';$('apAddress').textContent='http://'+(device.apIp||'192.168.4.1');$('activation').placeholder=device.activationPrefix+'...';if(device.activated){$('dashboard').classList.remove('hidden');$('activationPanel').classList.add('hidden');await Promise.all([refresh(),loadSavedNetworks()]);scanWifi();setInterval(refresh,1000)}else{$('activationPanel').classList.remove('hidden');$('connection').textContent='未激活 · '+device.edition}}catch(e){$('connection').textContent='连接断开';showToast('无法读取设备信息，请刷新页面重试','error',5000)}}
async function refresh(){try{const s=await api('/api/status');$('connection').textContent=(s.valid?'已激活':'数据异常')+' · '+s.ip;if(!s.valid){$('vout').textContent='--';$('current').textContent='--';$('power').textContent='--';$('energy').textContent='--';return}$('vout').textContent=s.vout.toFixed(3)+' V';const total=s.ports.reduce((n,p)=>n+p.current,0);$('current').textContent=total.toFixed(3)+' A';$('power').textContent=s.power.toFixed(2)+' W';$('energy').textContent=s.energy.toFixed(2)+' Wh';setPort('a',s.ports[0]);setPort('c',s.ports[1])}catch(e){$('connection').textContent='连接断开'}}
async function activate(){const token=$('activation').value.trim(),button=$('activationButton');if(!token){setActionStatus('activationStatus','请先输入激活码','warning');return}button.disabled=true;button.textContent='正在激活…';setActionStatus('activationStatus','正在验证并保存激活信息…','info',true);try{await api('/api/activation',{method:'POST',body:JSON.stringify({token})});setActionStatus('activationStatus','激活成功，设备正在重启，请稍候重新连接','success');showToast('设备激活成功')}catch(e){setActionStatus('activationStatus',errorText(e.message),'error');button.disabled=false;button.textContent='提交激活码'}}
function setWifiBusy(busy){const button=$('wifiConnectButton');button.disabled=busy;button.textContent=busy?'连接中…':'连接 Wi-Fi'}
async function saveWifi(){const ssid=$('ssid').value.trim();if(!ssid){setActionStatus('wifiStatus','请先选择或填写 Wi-Fi','warning');return}$('wifiSuccess').classList.add('hidden');setWifiBusy(true);setActionStatus('wifiStatus','正在向 '+ssid+' 发起连接，请保持页面打开…','info',true);try{await api('/api/wifi',{method:'POST',body:JSON.stringify({ssid,password:$('wifiPassword').value})});watchWifi()}catch(e){setWifiBusy(false);setActionStatus('wifiStatus',errorText(e.message),'error')}}
function showWifiSuccess(s){const target=$('wifiSuccess');target.replaceChildren();target.classList.remove('hidden');const title=document.createElement('strong');title.textContent='已连接到 '+s.ssid;const guide=document.createElement('div');guide.textContent='请将手机切换到该 Wi-Fi，然后访问：';const ip=document.createElement('a');ip.href='http://'+s.ip;ip.textContent='http://'+s.ip;const separator=document.createTextNode(' 或 ');const host=document.createElement('a');host.href='http://'+s.hostname;host.textContent='http://'+s.hostname;const countdown=document.createElement('div');countdown.style.marginTop='5px';target.append(title,guide,ip,separator,host,countdown);clearInterval(wifiCountdownTimer);let remaining=Math.max(0,+s.apShutdownSeconds||0);const update=()=>{countdown.textContent=remaining>0?'设备热点将在 '+remaining+' 秒后关闭，请尽快切换网络。':'设备热点即将关闭，请切换到 '+s.ssid+'。';if(remaining<=0)clearInterval(wifiCountdownTimer);remaining--};update();if(remaining>=0)wifiCountdownTimer=setInterval(update,1000)}
async function watchWifi(){clearTimeout(wifiTimer);try{const s=await api('/api/wifi/status');if(s.state==='connected'){setWifiBusy(false);setActionStatus('wifiStatus','Wi-Fi 连接成功','success');showWifiSuccess(s);await loadSavedNetworks();showToast('Wi-Fi 已连接到 '+s.ssid);return}if(s.state==='failed'){setWifiBusy(false);setActionStatus('wifiStatus',errorText(s.error),'error');return}setActionStatus('wifiStatus','正在连接 '+(s.ssid||'Wi-Fi')+'，请保持当前页面打开…','info',true);wifiTimer=setTimeout(watchWifi,1000)}catch(e){setWifiBusy(false);setActionStatus('wifiStatus','设备热点可能正在切换，请连接目标 Wi-Fi 后访问设备的新 IP 地址','warning')}}
async function scanWifi(){const button=$('scanButton'),select=$('wifiNetworks');button.disabled=true;button.textContent='扫描中…';select.disabled=true;select.innerHTML='<option value="">正在扫描附近 Wi-Fi…</option>';setActionStatus('wifiStatus','正在扫描附近 Wi-Fi，请稍候…','info',true);try{const data=await api('/api/wifi/scan');select.innerHTML='<option value="">请选择 Wi-Fi</option>';for(const n of data.networks){const option=document.createElement('option');option.value=n.ssid;option.textContent=n.ssid+' · '+n.rssi+' dBm · '+(n.secure?'加密':'开放');select.appendChild(option)}if(data.networks.length){setActionStatus('wifiStatus','扫描完成，共发现 '+data.networks.length+' 个 Wi-Fi','success')}else{select.innerHTML='<option value="">未扫描到 Wi-Fi，可手动填写</option>';setActionStatus('wifiStatus','未发现可用 Wi-Fi，可重新扫描或手动填写隐藏网络','warning')}}catch(e){select.innerHTML='<option value="">扫描失败，可手动填写</option>';setActionStatus('wifiStatus',errorText(e.message),'error');showToast('Wi-Fi 扫描失败','error')}finally{button.disabled=false;button.textContent='重新扫描';select.disabled=false}}
function selectWifi(){const value=$('wifiNetworks').value;if(value)$('ssid').value=value}
async function loadSavedNetworks(){const target=$('savedNetworks');try{const data=await api('/api/wifi/saved');target.replaceChildren();const title=document.createElement('div');title.className='hint';title.textContent='已记忆网络（最多 '+data.limit+' 个）';target.appendChild(title);for(const network of data.networks){const row=document.createElement('div');row.className='saved-network';const name=document.createElement('span');name.className='saved-name';name.textContent=network.ssid+(network.connected?' · 当前连接':'');const button=document.createElement('button');button.type='button';button.className='secondary forget';button.textContent='删除';button.onclick=()=>forgetWifi(network.ssid);row.append(name,button);target.appendChild(row)}if(!data.networks.length){const empty=document.createElement('div');empty.className='hint';empty.textContent='暂无已记忆网络';target.appendChild(empty)}}catch(e){target.textContent=''}}
async function forgetWifi(ssid){if(!confirm('删除已记忆网络 “'+ssid+'”？'))return;try{await api('/api/wifi/saved',{method:'DELETE',body:JSON.stringify({ssid})});await loadSavedNetworks();setActionStatus('wifiStatus','已删除记忆网络 '+ssid,'success');showToast('已删除 '+ssid)}catch(e){setActionStatus('wifiStatus','删除失败，请重试','error')}}
boot();
</script>
</body>
</html>
)SW3566UI";
}
