#include "webconfig.h"

#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <AsyncJson.h>
#include <ArduinoJson.h>

#include "../settings.h"
#include "../storage.h"

namespace {

AsyncWebServer server(80);

webconfig::Status          g_status = {};
volatile webconfig::Action g_action = webconfig::ACT_NONE;
volatile int               g_arg    = 0;
char                       g_result[96] = "";  // last import/export message

// Single-page config UI. Talks to the /api/* endpoints below via fetch().
const char INDEX_HTML[] PROGMEM = R"HTML(<!doctype html>
<html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>begonia-irc config</title>
<style>
 :root{--bg:#0D1B2A;--bar:#132F4C;--line:#1E3A5F;--text:#C8D6E5;--muted:#7A8BA0;--accent:#4EA1D3;--err:#E0777D}
 *{box-sizing:border-box}
 body{margin:0;font:15px/1.4 system-ui,sans-serif;background:var(--bg);color:var(--text)}
 header{background:var(--bar);border-bottom:1px solid var(--line);padding:12px 16px;font-weight:600}
 main{max-width:680px;margin:0 auto;padding:16px}
 section{background:var(--bar);border:1px solid var(--line);border-radius:8px;padding:14px 16px;margin:0 0 16px}
 h2{margin:0 0 10px;font-size:14px;color:var(--accent);text-transform:uppercase;letter-spacing:.05em}
 label{display:block;font-size:12px;color:var(--muted);margin:8px 0 3px}
 input{width:100%;padding:8px;border-radius:6px;border:1px solid var(--line);background:var(--bg);color:var(--text)}
 button{background:var(--accent);color:#0D1B2A;border:0;border-radius:6px;padding:8px 14px;font-weight:600;cursor:pointer}
 button.ghost{background:transparent;color:var(--text);border:1px solid var(--line)}
 .row{display:flex;gap:8px;align-items:flex-end;flex-wrap:wrap}
 .row>div{flex:1;min-width:120px}
 .stats{display:grid;grid-template-columns:1fr 1fr;gap:6px 16px;font-size:14px}
 .stats b{color:var(--muted);font-weight:400}
 table{width:100%;border-collapse:collapse;font-size:14px}
 td,th{text-align:left;padding:6px 4px;border-bottom:1px solid var(--line)}
 .actions{margin-top:10px;display:flex;gap:8px}
 .savebar{position:sticky;bottom:0;display:flex;justify-content:flex-end;align-items:center;gap:12px;
   padding:12px 0;background:var(--bg);border-top:1px solid var(--line)}
 .savebar button{padding:10px 22px;font-size:15px}
 #savemsg{color:var(--accent);font-size:13px}
 .modal{position:fixed;inset:0;background:rgba(0,0,0,.6);display:flex;align-items:center;
   justify-content:center;z-index:20;padding:16px}
 .dialog{background:var(--bar);border:1px solid var(--line);border-radius:10px;padding:18px;width:min(100%,360px)}
 .dialog h2{margin:0 0 12px}
 .chanlist{list-style:none;margin:0 0 12px;padding:0;max-height:44vh;overflow:auto}
 .chanlist li{display:flex;justify-content:space-between;align-items:center;padding:7px 2px;border-bottom:1px solid var(--line)}
 .chanlist button{background:transparent;color:var(--err);border:1px solid var(--line);border-radius:6px;padding:3px 10px}
 .chanlist .empty{color:var(--muted);border:0}
</style></head><body>
<header>begonia-irc &mdash; configuration</header>
<main>
 <section>
  <h2>Status</h2>
  <div class="stats" id="stats">loading&hellip;</div>
  <div class="actions"><button class="ghost" onclick="disconnect()">Disconnect</button></div>
 </section>

 <section>
  <h2>Settings</h2>
  <label>Nick</label><input id="nick">
  <label>Timezone</label><select id="tz"></select>
  <label>Chat font size</label>
  <select id="font"><option value="0">Small</option><option value="1">Medium</option>
   <option value="2">Large</option><option value="3">X-Large</option></select>
  <label>Theme <span style="color:var(--muted)">(device restarts to apply)</span></label>
  <select id="theme"><option value="0">Begonia Default Dark</option>
   <option value="1">Begonia Default Light</option><option value="2">Begonia Black</option></select>
  <label style="margin-top:10px"><input type="checkbox" id="colors"> Color nicknames in chat</label>
 </section>

 <section>
  <h2>Servers</h2>
  <div style="overflow-x:auto"><table id="servers"></table></div>
  <h2 style="margin-top:14px">Add server</h2>
  <div class="row">
   <div><label>Name</label><input id="s_name"></div>
   <div><label>Host</label><input id="s_host"></div>
   <div><label>Port</label><input id="s_port" value="6667"></div>
   <div><label>Nick (optional)</label><input id="s_nick" placeholder="(global)"></div>
  </div>
  <div class="actions"><button onclick="addServer()">Add</button></div>
  <p style="color:var(--muted);font-size:12px;margin:6px 0 0">Set channels with the “Channels” button after adding.</p>
 </section>

 <section>
  <h2>Import / Export</h2>
  <p style="color:var(--muted);font-size:13px;margin:0 0 6px">
   Saves / loads <code>/begonia/begonia-conf.json</code> on the SD card.</p>
  <div class="actions">
   <button onclick="expo()">Export to SD</button>
   <button class="ghost" onclick="impo()">Import from SD</button>
  </div>
  <div id="cfgmsg" style="margin-top:8px;color:var(--accent);font-size:13px"></div>
 </section>

 <div class="savebar">
  <span id="savemsg"></span>
  <button onclick="saveAll()">Save</button>
 </div>
</main>

<div id="chanmodal" class="modal" style="display:none">
 <div class="dialog">
  <h2 id="chan_title">Channels</h2>
  <ul id="chan_list" class="chanlist"></ul>
  <div class="row">
   <div style="flex:1"><input id="chan_new" placeholder="#channel" onkeydown="if(event.key=='Enter')addChanModal()"></div>
   <button onclick="addChanModal()">Add</button>
  </div>
  <div class="actions"><button class="ghost" onclick="closeChanModal()">Done</button></div>
 </div>
</div>
<script>
let servers=[];
const $=id=>document.getElementById(id);
async function j(u,o){const r=await fetch(u,o);return r.json();}
function fmtUp(s){const h=s/3600|0,m=s%3600/60|0;return h+'h '+m+'m';}
async function loadStats(){
 const s=await j('/api/stats');
 $('stats').innerHTML=
  '<b>Connection</b><span>'+(s.connected?(s.registered?'registered':'connecting'):'offline')+'</span>'+
  '<b>Server</b><span>'+s.server+'</span>'+
  '<b>Channel</b><span>'+(s.channel||'&mdash;')+'</span>'+
  '<b>Nick</b><span>'+s.nick+'</span>'+
  '<b>IP</b><span>'+s.ip+'</span>'+
  '<b>WiFi</b><span>'+s.rssi+' dBm</span>'+
  '<b>Uptime</b><span>'+fmtUp(s.uptime)+'</span>'+
  '<b>Free heap</b><span>'+(s.heap/1024|0)+' KB</span>'+
  '<b>SD card</b><span>'+(s.sd?'mounted':'none')+'</span>';
 if(s.result)$('cfgmsg').textContent=s.result;
}
async function loadSettings(){const s=await j('/api/settings');$('nick').value=s.nick;setTz(s.timezone);$('font').value=s.fontSize;$('theme').value=s.theme;$('colors').checked=s.colors;}
function esc(v){return (''+(v==null?'':v)).replace(/"/g,'&quot;');}
function inp(i,k,v,w){return '<input value="'+esc(v)+'"'+(w?' style="width:'+w+'"':'')+' onchange="setField('+i+',\''+k+'\',this.value)">';}
// Render the table from the in-memory servers[] (does NOT re-fetch, so unsaved
// edits survive). loadServers() fetches from the device, then renders.
function renderServers(){
 let h='<tr><th>Name</th><th>Host</th><th>Port</th><th>Nick</th><th>Channels</th><th title="Connect at startup">Startup</th><th></th></tr>';
 servers.forEach((s,i)=>{h+='<tr>'+
   '<td>'+inp(i,'name',s.name)+'</td>'+
   '<td>'+inp(i,'host',s.host)+'</td>'+
   '<td>'+inp(i,'port',s.port,'64px')+'</td>'+
   '<td>'+inp(i,'nick',s.nick)+'</td>'+
   '<td><button class="ghost" onclick="openChanModal('+i+')">Channels ('+((s.channels||[]).length)+')</button></td>'+
   '<td style="text-align:center"><input type="radio" name="autostart" '+(s.autostart?'checked':'')+' onclick="setAutostart('+i+')"></td>'+
   '<td><button onclick="connect('+i+')">Connect</button> '+
   '<button class="ghost" onclick="delServer('+i+')">Delete</button></td></tr>';});
 $('servers').innerHTML=h;
}
function setAutostart(i){servers.forEach((s,k)=>s.autostart=(k==i));}
async function loadServers(){servers=await j('/api/servers');renderServers();}
// Edits are held in memory (servers[]) and persisted by the unified Save button.
function saveServers(){return j('/api/servers',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(servers)});}
function setField(i,k,v){servers[i][k]=(k=='port'?(+v||6667):v);}
function addServer(){
 servers.push({name:$('s_name').value,host:$('s_host').value,port:+$('s_port').value||6667,nick:$('s_nick').value,channels:[]});
 $('s_name').value=$('s_host').value=$('s_nick').value='';renderServers();
}
function delServer(i){servers.splice(i,1);renderServers();}

// --- channel edit modal ---
let chanIdx=-1;
function openChanModal(i){chanIdx=i;renderChanModal();$('chanmodal').style.display='flex';$('chan_new').focus();}
function closeChanModal(){$('chanmodal').style.display='none';chanIdx=-1;renderServers();}
function renderChanModal(){
 const s=servers[chanIdx];
 $('chan_title').textContent='Channels — '+(s.name||s.host||'server');
 const ch=s.channels||[];
 $('chan_list').innerHTML=ch.length
   ? ch.map((c,k)=>'<li><span>'+c+'</span><button onclick="removeChan('+k+')">Remove</button></li>').join('')
   : '<li class="empty">No channels yet.</li>';
}
function addChanModal(){
 let v=$('chan_new').value.trim();if(!v)return;
 if(!/^[#&]/.test(v))v='#'+v;               // default to a # channel
 const ch=servers[chanIdx].channels||(servers[chanIdx].channels=[]);
 if(!ch.includes(v))ch.push(v);
 $('chan_new').value='';renderChanModal();
}
function removeChan(k){servers[chanIdx].channels.splice(k,1);renderChanModal();}
function saveSettings(){return j('/api/settings',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({nick:$('nick').value,timezone:$('tz').value,fontSize:+$('font').value,theme:+$('theme').value,colors:$('colors').checked})});}
async function saveAll(){$('savemsg').textContent='Saving…';await saveSettings();await saveServers();$('savemsg').textContent='Saved ✓';setTimeout(()=>$('savemsg').textContent='',2000);}
async function connect(i){await saveServers();j('/api/connect',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({index:i})});}
function disconnect(){j('/api/disconnect',{method:'POST'});}
function expo(){$('cfgmsg').textContent='Exporting…';j('/api/export',{method:'POST'}).then(()=>setTimeout(loadStats,400));}
function impo(){if(!confirm('Import config from SD? This overwrites the current settings and server list.'))return;$('cfgmsg').textContent='Importing…';j('/api/import',{method:'POST'}).then(()=>setTimeout(()=>{loadSettings();loadServers();loadStats();},600));}
// Timezones as [label, POSIX TZ string]. Covers every UTC offset + major zones.
const TZS=[
["(UTC-11:00) Samoa / Midway","SST11"],
["(UTC-10:00) Hawaii","HST10"],
["(UTC-09:30) Marquesas","<-0930>9:30"],
["(UTC-09:00) Alaska","AKST9AKDT,M3.2.0,M11.1.0"],
["(UTC-08:00) US Pacific","PST8PDT,M3.2.0,M11.1.0"],
["(UTC-07:00) US Mountain","MST7MDT,M3.2.0,M11.1.0"],
["(UTC-07:00) Arizona (no DST)","MST7"],
["(UTC-06:00) US Central","CST6CDT,M3.2.0,M11.1.0"],
["(UTC-06:00) Mexico City","CST6"],
["(UTC-05:00) US Eastern","EST5EDT,M3.2.0,M11.1.0"],
["(UTC-05:00) Bogota / Lima","<-05>5"],
["(UTC-04:00) Atlantic (Halifax)","AST4ADT,M3.2.0,M11.1.0"],
["(UTC-04:00) Caracas","<-04>4"],
["(UTC-04:00) Santiago","<-04>4<-03>,M9.1.6/24,M4.1.6/24"],
["(UTC-03:30) Newfoundland","NST3:30NDT,M3.2.0,M11.1.0"],
["(UTC-03:00) Sao Paulo","<-03>3"],
["(UTC-03:00) Buenos Aires","<-03>3"],
["(UTC-02:00) South Georgia","<-02>2"],
["(UTC-01:00) Azores","<-01>1<+00>,M3.5.0/0,M10.5.0/1"],
["(UTC-01:00) Cape Verde","<-01>1"],
["(UTC+00:00) UTC","UTC0"],
["(UTC+00:00) London / Dublin","GMT0BST,M3.5.0/1,M10.5.0"],
["(UTC+00:00) Lisbon","WET0WEST,M3.5.0/1,M10.5.0"],
["(UTC+01:00) Central Europe (Berlin/Paris)","CET-1CEST,M3.5.0,M10.5.0/3"],
["(UTC+01:00) Lagos (West Africa)","WAT-1"],
["(UTC+02:00) Eastern Europe (Athens/Helsinki)","EET-2EEST,M3.5.0/3,M10.5.0/4"],
["(UTC+02:00) Johannesburg","SAST-2"],
["(UTC+02:00) Cairo","EET-2EEST,M4.5.5,M10.5.4"],
["(UTC+02:00) Jerusalem","IST-2IDT,M3.4.4/26,M10.5.0"],
["(UTC+03:00) Moscow","MSK-3"],
["(UTC+03:00) Istanbul","<+03>-3"],
["(UTC+03:00) Nairobi","EAT-3"],
["(UTC+03:30) Tehran","<+0330>-3:30"],
["(UTC+04:00) Dubai","<+04>-4"],
["(UTC+04:30) Kabul","<+0430>-4:30"],
["(UTC+05:00) Karachi","PKT-5"],
["(UTC+05:30) India (Kolkata)","IST-5:30"],
["(UTC+05:45) Kathmandu","<+0545>-5:45"],
["(UTC+06:00) Dhaka","<+06>-6"],
["(UTC+06:30) Yangon","<+0630>-6:30"],
["(UTC+07:00) Bangkok / Jakarta","<+07>-7"],
["(UTC+08:00) China (Shanghai)","CST-8"],
["(UTC+08:00) Singapore","<+08>-8"],
["(UTC+08:00) Perth","AWST-8"],
["(UTC+09:00) Japan (Tokyo)","JST-9"],
["(UTC+09:00) Korea (Seoul)","KST-9"],
["(UTC+09:30) Darwin","ACST-9:30"],
["(UTC+09:30) Adelaide","ACST-9:30ACDT,M10.1.0,M4.1.0/3"],
["(UTC+10:00) Brisbane","AEST-10"],
["(UTC+10:00) Sydney / Melbourne","AEST-10AEDT,M10.1.0,M4.1.0/3"],
["(UTC+11:00) Solomon Islands","<+11>-11"],
["(UTC+12:00) Auckland","NZST-12NZDT,M9.5.0,M4.1.0/3"],
["(UTC+12:45) Chatham","<+1245>-12:45<+1345>,M9.5.0/2:45,M4.1.0/3:45"],
["(UTC+13:00) Tongatapu","<+13>-13"],
["(UTC+14:00) Kiritimati","<+14>-14"],
];
function he(s){return s.replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;').replace(/"/g,'&quot;');}
function buildTz(){$('tz').innerHTML=TZS.map(z=>'<option value="'+he(z[1])+'">'+he(z[0])+'</option>').join('');}
// Select the saved zone; if it isn't a known one, add it as a custom entry.
function setTz(tz){const s=$('tz');s.value=tz;if(s.value!==tz){const o=document.createElement('option');o.value=tz;o.textContent='Custom: '+tz;s.appendChild(o);s.value=tz;}}
buildTz();loadSettings();loadServers();loadStats();setInterval(loadStats,3000);
</script>
</body></html>)HTML";

void handleStats(AsyncWebServerRequest* req) {
    JsonDocument doc;
    doc["nick"]       = g_status.nick;
    doc["server"]     = g_status.server;
    doc["channel"]    = g_status.channel;
    doc["connected"]  = g_status.connected;
    doc["registered"] = g_status.registered;
    doc["ip"]         = WiFi.localIP().toString();
    doc["rssi"]       = WiFi.RSSI();
    doc["uptime"]     = (uint32_t)(millis() / 1000);
    doc["heap"]       = ESP.getFreeHeap();
    doc["sd"]         = storage::available();
    doc["result"]     = g_result;
    String out;
    serializeJson(doc, out);
    req->send(200, "application/json", out);
}

void handleGetSettings(AsyncWebServerRequest* req) {
    JsonDocument doc;
    doc["nick"]     = settings::nick();
    doc["timezone"] = settings::timezone();
    doc["fontSize"] = settings::fontSize();
    doc["colors"]   = settings::colorsEnabled();
    doc["theme"]    = settings::theme();
    String out;
    serializeJson(doc, out);
    req->send(200, "application/json", out);
}

}  // namespace

namespace webconfig {

void setStatus(const Status& s) { g_status = s; }

void setResult(const char* msg) {
    strncpy(g_result, msg ? msg : "", sizeof(g_result) - 1);
    g_result[sizeof(g_result) - 1] = '\0';
}

Action takeAction(int* arg) {
    Action a = g_action;
    if (a != ACT_NONE) {
        *arg = g_arg;
        g_action = ACT_NONE;
    }
    return a;
}

void begin() {
    server.on("/", HTTP_GET, [](AsyncWebServerRequest* req) {
        req->send_P(200, "text/html", INDEX_HTML);
    });

    server.on("/api/stats",    HTTP_GET, handleStats);
    server.on("/api/settings", HTTP_GET, handleGetSettings);
    server.on("/api/servers",  HTTP_GET, [](AsyncWebServerRequest* req) {
        req->send(200, "application/json", settings::serversJson());
    });
    server.on("/api/disconnect", HTTP_POST, [](AsyncWebServerRequest* req) {
        g_action = ACT_DISCONNECT;
        req->send(200, "application/json", "{\"ok\":true}");
    });
    server.on("/api/export", HTTP_POST, [](AsyncWebServerRequest* req) {
        g_action = ACT_EXPORT;
        req->send(200, "application/json", "{\"ok\":true}");
    });
    server.on("/api/import", HTTP_POST, [](AsyncWebServerRequest* req) {
        g_action = ACT_IMPORT;
        req->send(200, "application/json", "{\"ok\":true}");
    });

    // POST /api/settings  { nick, timezone }
    server.addHandler(new AsyncCallbackJsonWebHandler(
        "/api/settings", [](AsyncWebServerRequest* req, JsonVariant& json) {
            JsonObject o = json.as<JsonObject>();
            if (!o["nick"].isNull())     settings::setNick(o["nick"].as<String>());
            if (!o["timezone"].isNull()) settings::setTimezone(o["timezone"].as<String>());
            if (!o["fontSize"].isNull()) settings::setFontSize(o["fontSize"].as<int>());
            if (!o["colors"].isNull())   settings::setColorsEnabled(o["colors"].as<bool>());
            if (!o["theme"].isNull())    settings::setTheme(o["theme"].as<int>());
            g_action = ACT_APPLY_SETTINGS;
            req->send(200, "application/json", "{\"ok\":true}");
        }));

    // POST /api/servers  [ {name,host,port,nick}, ... ]  (replaces the list)
    server.addHandler(new AsyncCallbackJsonWebHandler(
        "/api/servers", [](AsyncWebServerRequest* req, JsonVariant& json) {
            String out;
            serializeJson(json, out);
            settings::setServersJson(out);
            req->send(200, "application/json", "{\"ok\":true}");
        }));

    // POST /api/connect  { index }
    server.addHandler(new AsyncCallbackJsonWebHandler(
        "/api/connect", [](AsyncWebServerRequest* req, JsonVariant& json) {
            g_arg    = json["index"] | 0;
            g_action = ACT_CONNECT;
            req->send(200, "application/json", "{\"ok\":true}");
        }));

    server.begin();
}

}  // namespace webconfig
