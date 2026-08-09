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
 :root{--bg:#0D1B2A;--bar:#132F4C;--line:#1E3A5F;--text:#C8D6E5;--muted:#7A8BA0;--accent:#4EA1D3}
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
  <label>Timezone (POSIX TZ)</label><input id="tz">
  <label>Chat font size</label>
  <select id="font"><option value="0">Small</option><option value="1">Medium</option>
   <option value="2">Large</option><option value="3">X-Large</option></select>
  <label style="margin-top:10px"><input type="checkbox" id="colors"> Color nicknames in chat</label>
  <div class="actions"><button onclick="saveSettings()">Save settings</button></div>
 </section>

 <section>
  <h2>Servers</h2>
  <table id="servers"></table>
  <h2 style="margin-top:14px">Add server</h2>
  <div class="row">
   <div><label>Name</label><input id="s_name"></div>
   <div><label>Host</label><input id="s_host"></div>
   <div><label>Port</label><input id="s_port" value="6667"></div>
   <div><label>Nick (optional)</label><input id="s_nick"></div>
  </div>
  <label>Channels (space-separated, e.g. #foo #bar)</label><input id="s_chans">
  <div class="actions"><button onclick="addServer()">Add</button></div>
 </section>

 <section>
  <h2>Import / Export</h2>
  <p style="color:var(--muted);font-size:13px;margin:0 0 6px">
   Saves / loads <code>/begonia-config.json</code> on the SD card.</p>
  <div class="actions">
   <button onclick="expo()">Export to SD</button>
   <button class="ghost" onclick="impo()">Import from SD</button>
  </div>
  <div id="cfgmsg" style="margin-top:8px;color:var(--accent);font-size:13px"></div>
 </section>
</main>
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
async function loadSettings(){const s=await j('/api/settings');$('nick').value=s.nick;$('tz').value=s.timezone;$('font').value=s.fontSize;$('colors').checked=s.colors;}
function esc(v){return (v||'').replace(/"/g,'&quot;');}
async function loadServers(){
 servers=await j('/api/servers');
 let h='<tr><th>Name</th><th>Host</th><th>Port</th><th>Channels</th><th></th></tr>';
 servers.forEach((s,i)=>{h+='<tr><td>'+s.name+'</td><td>'+s.host+'</td><td>'+s.port+
   '</td><td><input value="'+esc((s.channels||[]).join(' '))+'" onchange="setCh('+i+',this.value)"></td>'+
   '<td><button onclick="connect('+i+')">Connect</button> '+
   '<button class="ghost" onclick="delServer('+i+')">Delete</button></td></tr>';});
 $('servers').innerHTML=h;
}
function toChans(v){return v.trim()?v.trim().split(/\s+/):[];}
function saveServers(){return j('/api/servers',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(servers)});}
async function setCh(i,v){servers[i].channels=toChans(v);await saveServers();}
async function addServer(){
 servers.push({name:$('s_name').value,host:$('s_host').value,port:+$('s_port').value||6667,nick:$('s_nick').value,channels:toChans($('s_chans').value)});
 await saveServers();$('s_name').value=$('s_host').value=$('s_nick').value=$('s_chans').value='';loadServers();
}
async function delServer(i){servers.splice(i,1);await saveServers();loadServers();}
function connect(i){j('/api/connect',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({index:i})});}
function disconnect(){j('/api/disconnect',{method:'POST'});}
function saveSettings(){j('/api/settings',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({nick:$('nick').value,timezone:$('tz').value,fontSize:+$('font').value,colors:$('colors').checked})});}
function expo(){$('cfgmsg').textContent='Exporting…';j('/api/export',{method:'POST'}).then(()=>setTimeout(loadStats,400));}
function impo(){if(!confirm('Import config from SD? This overwrites the current settings and server list.'))return;$('cfgmsg').textContent='Importing…';j('/api/import',{method:'POST'}).then(()=>setTimeout(()=>{loadSettings();loadServers();loadStats();},600));}
loadSettings();loadServers();loadStats();setInterval(loadStats,3000);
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
