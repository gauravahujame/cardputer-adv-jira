#include "jira.h"
#include "jira_roots.h"
#include "jira_logic.h"
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <time.h>

namespace jira {
namespace {
Config cfg;
Snapshot data;
Snapshot staging;  // Reused by the single sync worker; never placed on its stack.
SemaphoreHandle_t lock;
TaskHandle_t workerHandle = nullptr;
volatile bool active = false;
bool pending = false, detailPending = false, authenticated = false;
String detailKey;
volatile uint32_t lastAttempt = 0;
uint32_t stateRevision = 0;
constexpr size_t kMaxConfigBytes = 8192;
constexpr size_t kJsonCapacity = 24576;
constexpr size_t kMaxResponseBytes = 65536;

String bounded(const char* value, size_t limit) { String s = value ? value : ""; if (s.length() > limit) s.remove(limit); return s; }
bool due(uint32_t now, uint32_t when) { return (int32_t)(now - when) >= 0; }
void setState(State state, const char* message = "") {
  xSemaphoreTake(lock, portMAX_DELAY);
  data.state = state; data.message = message; data.busy = state == State::Loading;
  ++stateRevision;
  xSemaphoreGive(lock);
}
bool validSite(const String& s) {
  if (!s.startsWith("https://") || s.length() < 12 || s.length() >= 160 ||
      s.indexOf('@') >= 0 || s.indexOf('?') >= 0 || s.indexOf('#') >= 0 || s.indexOf(' ') >= 0) return false;
  int slash=s.indexOf('/',8);
  int hostEnd=slash<0?s.length():slash;
  for (int i=8; i<hostEnd; ++i)
    if (!isalnum((unsigned char)s[i]) && s[i]!='.' && s[i]!='-') return false;
  for (int i=slash; i>=0 && i<(int)s.length(); ++i) if (s[i]!='/') return false;
  return true;
}
String baseUrl() {
  if (cfg.scoped) return "https://api.atlassian.com/ex/jira/" + cfg.cloudId;
  String s = cfg.site;
  while (s.endsWith("/")) s.remove(s.length()-1);
  return s;
}
uint32_t cacheIdentity() {
  uint32_t hash=2166136261u;
  auto add=[&hash](const String& value) {
    for (size_t i=0;i<value.length();++i) { hash^=(uint8_t)value[i]; hash*=16777619u; }
    hash^=0xff; hash*=16777619u;
  };
  add(cfg.site); add(cfg.email); add(cfg.cloudId); add(cfg.jql);
  for (uint8_t i=0;i<cfg.boardCount;i++) {
    add(String(cfg.boards[i].id)); add(cfg.boards[i].jql);
    add(cfg.boards[i].enabled?"1":"0");
  }
  return hash;
}
String encoded(const String& s) {
  const char* hex = "0123456789ABCDEF"; String out; out.reserve(s.length()*3);
  for (size_t i=0;i<s.length();++i) {
    uint8_t c=s[i];
    if (isalnum(c) || c=='-' || c=='_' || c=='.' || c=='~') out += char(c);
    else { out += '%'; out += hex[c>>4]; out += hex[c&15]; }
  }
  return out;
}
String apiPath(uint8_t board, const String& token, uint8_t pageSize) {
  String path;
  if (board < cfg.boardCount) {
    path = "/rest/software/1.0/board/" + String(cfg.boards[board].id) + "/issue?maxResults=" + String(pageSize);
    const String& jql = cfg.boards[board].jql.length() ? cfg.boards[board].jql : cfg.jql;
    path += "&jql=" + encoded(jql.length() ? jql : "assignee = currentUser() AND statusCategory != Done");
  } else {
    path = "/rest/api/3/search/jql?maxResults=" + String(pageSize);
    path += "&jql=" + encoded(cfg.jql.length() ? cfg.jql : "assignee = currentUser() AND statusCategory != Done");
  }
  path += "&fields=summary,status,priority,issuetype,updated";
  if (token.length()) path += "&nextPageToken=" + encoded(token);
  return path;
}
void description(JsonVariantConst node, String& out, uint8_t depth=0) {
  if (depth>12 || out.length()>=1000) return;
  if (node.is<const char*>()) { out += bounded(node.as<const char*>(), 1000-out.length()); return; }
  if (node.is<JsonObjectConst>()) {
    JsonObjectConst obj=node.as<JsonObjectConst>();
    if (obj["type"] == "text") out += bounded(obj["text"] | "", 1000-out.length());
    JsonArrayConst children=obj["content"].as<JsonArrayConst>();
    for (JsonVariantConst child: children) description(child,out,depth+1);
    if (obj["type"] == "paragraph" || obj["type"] == "heading" || obj["type"] == "listItem") out += '\n';
  } else if (node.is<JsonArrayConst>()) for (JsonVariantConst child:node.as<JsonArrayConst>()) description(child,out,depth+1);
  if (out.length()>1000) out.remove(1000);
}
// Caller owns the HTTP response and must end it before the TLS client is destroyed.
int get(const String& path, DynamicJsonDocument& doc, uint32_t& retryMs) {
  if (WiFi.status()!=WL_CONNECTED || !active) return -100;
  WiFiClientSecure client;
  client.setCACert(kJiraRootCAs);
  client.setHandshakeTimeout(cfg.timeoutSeconds);
  HTTPClient http;
  http.setConnectTimeout(cfg.timeoutSeconds*1000);
  http.setTimeout(cfg.timeoutSeconds*1000);
  http.useHTTP10(true); // Stream parser requires an unchunked body.
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if (!http.begin(client, baseUrl()+path)) return -101;
  http.setAuthorization(cfg.email.c_str(),cfg.token.c_str());
  http.addHeader("Accept","application/json");
  const char* headers[]={"Retry-After"}; http.collectHeaders(headers,1);
  int status=http.GET();
  if (status==429 || status==503) {
    String header=http.header("Retry-After");
    int seconds=header.toInt();
    if (seconds<=0 && header.length()) {
      tm parsed={};
      if (strptime(header.c_str(),"%a, %d %b %Y %H:%M:%S GMT",&parsed))
        seconds=max(1,(int)(mktime(&parsed)-time(nullptr)));
    }
    retryMs=(uint32_t)constrain(seconds>0?seconds:30,1,300)*1000;
  }
  if (status==200) {
    int length=http.getSize();
    if (length>(int)kMaxResponseBytes) status=-102;
    else {
      DeserializationError error=deserializeJson(doc,http.getStream(),DeserializationOption::NestingLimit(16));
      if (error) status=-103;
    }
  }
  if (status<0) {
    char tlsError[80]={};
    int tlsCode=client.lastError(tlsError,sizeof(tlsError));
    Serial.printf("Jira transport status=%d tls=%d detail=%s heap=%u largest=%u\n",
                  status,tlsCode,tlsError,(unsigned)ESP.getFreeHeap(),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  }
  http.end();
  return status;
}
int getWithRetry(const String& path, DynamicJsonDocument& doc) {
  uint32_t retryMs=0;
  int code=get(path,doc,retryMs);
  if (jira_logic::retryable(code) && retryMs) {
    uint32_t until=millis()+retryMs;
    while (active && WiFi.status()==WL_CONNECTED && !due(millis(),until))
      vTaskDelay(pdMS_TO_TICKS(100));
    if (active && WiFi.status()==WL_CONNECTED) { doc.clear(); code=get(path,doc,retryMs); }
  }
  return code;
}
bool loadConfig() {
  if (!SD.cardType()) { setState(State::ConfigError,"SD missing"); return false; }
  File file=SD.open("/config/jira.json",FILE_READ);
  if (!file) { setState(State::ConfigError,"/config/jira.json missing"); return false; }
  if (file.size()>kMaxConfigBytes) { file.close(); setState(State::ConfigError,"Config too large"); return false; }
  DynamicJsonDocument doc(kMaxConfigBytes);
  auto error=deserializeJson(doc,file); file.close();
  if (error || !doc.is<JsonObject>()) { setState(State::ConfigError,"Invalid JSON"); return false; }
  Config next;
  JsonObject root=doc.as<JsonObject>();
  if ((int)(root["version"] | 0)!=1) { setState(State::ConfigError,"Config version must be 1"); return false; }
  next.enabled=root["enabled"] | false;
  if (!next.enabled) { cfg=next; setState(State::Disabled,"Jira disabled"); return false; }
  JsonObject auth=root["auth"].as<JsonObject>();
  next.site=bounded(root["site_url"] | "",159);
  next.email=bounded(auth["email"] | "",160);
  next.token=bounded(auth["api_token"] | "",512);
  next.scoped=auth["scoped_token"] | false;
  next.cloudId=bounded(auth["cloud_id"] | "",100);
  for (size_t i=0;i<next.cloudId.length();++i) if (!isalnum((unsigned char)next.cloudId[i]) && next.cloudId[i]!='-') {
    setState(State::ConfigError,"Invalid Cloud ID"); return false;
  }
  next.jql=bounded(root["jql"] | "",512);
  next.cache=root["persistent_cache"] | false;
  int pageSize=root["page_size"] | 10;
  int refreshMinutes=root["refresh_minutes"] | 15;
  int timeoutSeconds=root["request_timeout_seconds"] | 10;
  const char* sort=root["sort"] | "updated_desc";
  next.newestFirst=strcmp(sort,"key_asc")!=0;
  JsonArray boards=root["boards"].as<JsonArray>();
  if (!validSite(next.site) || next.email.indexOf('@')<1 || next.token.isEmpty() ||
      (next.scoped && (next.cloudId.isEmpty() || next.cloudId.indexOf('/')>=0)) ||
      pageSize<1 || pageSize>20 ||
      refreshMinutes<1 || refreshMinutes>1440 || timeoutSeconds<3 || timeoutSeconds>30 ||
      (strcmp(sort,"updated_desc") && strcmp(sort,"key_asc")) || boards.size()>kBoards) {
    setState(State::ConfigError,"Invalid Jira config"); return false;
  }
  next.pageSize=pageSize;
  next.refreshMinutes=refreshMinutes; next.timeoutSeconds=timeoutSeconds;
  for (JsonObject item:boards) {
    int boardId=item["id"] | 0;
    Board b; b.id=boardId; b.name=bounded(item["name"] | "",24);
    b.jql=bounded(item["jql"] | "",512); b.enabled=item["enabled"] | true;
    if (boardId<=0 || b.name.isEmpty()) { setState(State::ConfigError,"Invalid board"); return false; }
    for (uint8_t i=0; i<next.boardCount; ++i) if (next.boards[i].id==b.id) {
      setState(State::ConfigError,"Duplicate board ID"); return false;
    }
    next.boards[next.boardCount++]=b;
  }
  if (!next.boardCount && next.jql.isEmpty()) { setState(State::ConfigError,"Add board or JQL"); return false; }
  cfg=next; return true;
}
void loadCache() {
  if (!cfg.cache) return;
  File file=SD.open("/config/jira-cache.json",FILE_READ);
  if (!file || file.size()>kMaxResponseBytes) { if(file)file.close(); return; }
  DynamicJsonDocument doc(kJsonCapacity);
  if (deserializeJson(doc,file)) { file.close(); return; } file.close();
  if ((uint32_t)(doc["config_hash"] | 0u)!=cacheIdentity()) return;
  xSemaphoreTake(lock,portMAX_DELAY);
  data.count=0;
  for (JsonObject obj:doc["issues"].as<JsonArray>()) {
    if (data.count>=kIssues) break;
    Issue& issue=data.issues[data.count++];
    issue.key=bounded(obj["key"]|"",32); issue.summary=bounded(obj["summary"]|"",160);
    issue.status=bounded(obj["status"]|"",40); issue.category=bounded(obj["category"]|"",24);
    issue.priority=bounded(obj["priority"]|"",24); issue.type=bounded(obj["type"]|"",24);
    issue.updated=bounded(obj["updated"]|"",40); issue.boards=obj["boards"]|0;
  }
  data.lastSync=doc["last_sync"]|0;
  if (data.count) { data.state=State::Offline; data.message="Cached"; }
  ++stateRevision;
  xSemaphoreGive(lock);
}
void saveCache(const Snapshot& snap) {
  if (!cfg.cache || !SD.cardType()) return;
  DynamicJsonDocument doc(kJsonCapacity);
  doc["config_hash"]=cacheIdentity();
  doc["last_sync"]=snap.lastSync;
  JsonArray arr=doc.createNestedArray("issues");
  for (uint8_t i=0;i<snap.count;i++) {
    JsonObject obj=arr.createNestedObject(); const Issue& x=snap.issues[i];
    obj["key"]=x.key; obj["summary"]=x.summary; obj["status"]=x.status;
    obj["category"]=x.category; obj["priority"]=x.priority; obj["type"]=x.type;
    obj["updated"]=x.updated; obj["boards"]=x.boards;
  }
  if (doc.overflowed()) return;
  File file=SD.open("/config/jira-cache.tmp",FILE_WRITE);
  if (!file) return;
  size_t n=serializeJson(doc,file); file.close();
  if (n) { SD.remove("/config/jira-cache.json"); SD.rename("/config/jira-cache.tmp","/config/jira-cache.json"); }
}
void addIssue(Snapshot& snap, JsonObjectConst obj, uint8_t board) {
  String key=bounded(obj["key"]|"",32); if (key.isEmpty()) return;
  int existing=jira_logic::findIssue(snap.count,key.c_str(),[&snap](unsigned i) { return snap.issues[i].key.c_str(); });
  if (existing>=0) {
    if (board<kBoards) snap.issues[existing].boards |= 1u<<board;
    return;
  }
  if (snap.count>=kIssues) return;
  Issue& issue=snap.issues[snap.count++]; JsonObjectConst fields=obj["fields"].as<JsonObjectConst>();
  issue.key=key; issue.summary=bounded(fields["summary"]|"",160);
  issue.status=bounded(fields["status"]["name"]|"",40);
  issue.category=bounded(fields["status"]["statusCategory"]["key"]|"",24);
  issue.priority=bounded(fields["priority"]["name"]|"",24);
  issue.type=bounded(fields["issuetype"]["name"]|"",24);
  issue.updated=bounded(fields["updated"]|"",40);
  issue.boards=board<kBoards ? (1u<<board) : 0;
}
void sortIssues(Snapshot& snap) {
  for (uint8_t i=1;i<snap.count;i++) {
    Issue value=snap.issues[i]; int j=i-1;
    while (j>=0 && (cfg.newestFirst ? snap.issues[j].updated<value.updated : snap.issues[j].key>value.key)) {
      snap.issues[j+1]=snap.issues[j]; --j;
    }
    snap.issues[j+1]=value;
  }
}
void sync() {
  if (WiFi.status()!=WL_CONNECTED) { setState(State::Offline,"Wi-Fi disconnected"); return; }
  Serial.printf("Jira sync start: heap=%u largest=%u stack_watermark=%u\n",
                (unsigned)ESP.getFreeHeap(),
                (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT),
                (unsigned)uxTaskGetStackHighWaterMark(nullptr));
  if (time(nullptr)<1700000000) {
    configTime(0,0,"pool.ntp.org","time.google.com");
    for (int i=0;i<80 && active && WiFi.status()==WL_CONNECTED && time(nullptr)<1700000000;i++)
      vTaskDelay(pdMS_TO_TICKS(100));
    if (WiFi.status()!=WL_CONNECTED) { setState(State::Offline,"Wi-Fi disconnected"); return; }
    if (time(nullptr)<1700000000) { setState(State::Error,"Clock unavailable"); return; }
  }
  setState(State::Loading,"Syncing");
  if (!authenticated) {
    DynamicJsonDocument authDoc(2048);
    int code=getWithRetry("/rest/api/3/myself",authDoc);
    Serial.printf("Jira identity status=%d heap=%u stack_watermark=%u\n",
                  code, (unsigned)ESP.getFreeHeap(),
                  (unsigned)uxTaskGetStackHighWaterMark(nullptr));
    if (code!=200) {
      setState(code==401 || code==403 ? State::AuthError : State::Error,
               code==401 || code==403 ? "Authentication failed" : "Identity request failed");
      return;
    }
    if (!authDoc["accountId"].is<const char*>()) {
      setState(State::Error,"Invalid identity response"); return;
    }
    authenticated=true;
  }
  Snapshot& fresh=staging;
  for (uint8_t i=0;i<fresh.count;i++) fresh.issues[i]=Issue();
  fresh.count=0; fresh.lastSync=0; fresh.message="";
  fresh.busy=false; fresh.state=State::Ready;
  bool failed=false; int failureCode=0;
  const uint8_t end=cfg.boardCount ? cfg.boardCount : 1;
  String tokens[kBoards];
  uint8_t pages[kBoards]={};
  bool finished[kBoards]={};
  uint8_t remaining=0;
  for (uint8_t b=0;b<end;b++) {
    finished[b]=cfg.boardCount && !cfg.boards[b].enabled;
    if (!finished[b]) ++remaining;
  }
  const uint8_t requestPageSize=jira_logic::fairPageSize(cfg.pageSize,kIssues,remaining);
  // One page per board per round prevents the first large board from
  // consuming the entire in-memory issue allowance.
  while (active && remaining && fresh.count<kIssues && !failed) {
    for (uint8_t b=0;b<end && active && fresh.count<kIssues;b++) {
      if (finished[b]) continue;
      if (!active || WiFi.status()!=WL_CONNECTED) { failed=true; failureCode=-100; break; }
      DynamicJsonDocument doc(kJsonCapacity);
      int code=getWithRetry(apiPath(cfg.boardCount?b:kBoards,tokens[b],requestPageSize),doc);
      Serial.printf("Jira board=%u page=%u status=%d heap=%u stack_watermark=%u\n",
                    b, pages[b]+1, code, (unsigned)ESP.getFreeHeap(),
                    (unsigned)uxTaskGetStackHighWaterMark(nullptr));
      if (code!=200) {
        if (code==401 || code==403) { authenticated=false; setState(State::AuthError,"Authentication failed"); return; }
        failed=true; failureCode=code; break;
      }
      JsonArrayConst issues=doc["issues"].as<JsonArrayConst>();
      if (issues.isNull()) { failed=true; failureCode=-103; break; }
      for (JsonObjectConst issue:issues) addIssue(fresh,issue,b);
      String next=bounded(doc["nextPageToken"] | "",512);
      bool last=doc["isLast"] | false;
      ++pages[b];
      if (!jira_logic::nextPage(last,next.c_str(),tokens[b].c_str(),
                                pages[b],16,fresh.count,kIssues)) {
        finished[b]=true;
        --remaining;
      } else {
        tokens[b]=next;
      }
    }
  }
  if (failed) {
    const char* message=failureCode==404 ? "Board not found; old data" :
        failureCode==429 ? "Rate limited; old data" :
        failureCode>=500 ? "Server error; old data" :
        failureCode==-103 ? "Invalid response; old data" :
        "Sync failed; showing old data";
    // Keep the last successful list and timestamp. If this is the first sync,
    // show any pages that did arrive so the dashboard remains useful.
    xSemaphoreTake(lock,portMAX_DELAY);
    bool hadIssues=data.count!=0;
    xSemaphoreGive(lock);
    if (!hadIssues && fresh.count) {
      sortIssues(fresh);
      fresh.state=WiFi.status()!=WL_CONNECTED?State::Offline:State::Error;
      fresh.message=message;
      xSemaphoreTake(lock,portMAX_DELAY); data=fresh; ++stateRevision; xSemaphoreGive(lock);
    } else {
      setState(WiFi.status()!=WL_CONNECTED?State::Offline:State::Error,message);
    }
    return;
  }
  if (fresh.count) {
    sortIssues(fresh); fresh.lastSync=time(nullptr);
    fresh.state=State::Ready;
    fresh.message="";
    xSemaphoreTake(lock,portMAX_DELAY); data=fresh; ++stateRevision; xSemaphoreGive(lock);
    saveCache(fresh);
  } else {
    fresh.lastSync=time(nullptr); fresh.state=State::Empty; fresh.message="No matching issues";
    xSemaphoreTake(lock,portMAX_DELAY); data=fresh; ++stateRevision; xSemaphoreGive(lock);
    saveCache(fresh);
  }
}
void storeDescription(const String& key, const String& value) {
  xSemaphoreTake(lock,portMAX_DELAY);
  for (uint8_t i=0;i<data.count;i++) if (data.issues[i].key==key) {
    data.issues[i].description=value; ++stateRevision; break;
  }
  xSemaphoreGive(lock);
}
void fetchDetail(String key) {
  if (!active) return;
  if (WiFi.status()!=WL_CONNECTED) { storeDescription(key,"Description unavailable offline"); return; }
  DynamicJsonDocument doc(kJsonCapacity);
  int code=getWithRetry("/rest/api/3/issue/"+encoded(key)+"?fields=description,summary,status,priority,issuetype",doc);
  if (code!=200) {
    if (code==401||code==403) { authenticated=false; setState(State::AuthError,"Authentication failed"); }
    storeDescription(key,"Description unavailable"); return;
  }
  String value; description(doc["fields"]["description"],value);
  if (value.isEmpty()) value="No description";
  storeDescription(key,value);
}
void worker(void*) {
  bool wasConnected=false;
  for (;;) {
    if (!active) { ulTaskNotifyTake(pdTRUE,portMAX_DELAY); continue; }
    if (active && cfg.enabled) {
      bool connected=WiFi.status()==WL_CONNECTED;
      if (!connected && wasConnected) setState(State::Offline,"Wi-Fi disconnected");
      if (connected && !wasConnected) {
        xSemaphoreTake(lock,portMAX_DELAY); pending=true; xSemaphoreGive(lock);
        setState(State::Loading,"Connecting to Jira");
      }
      wasConnected=connected;
      bool run=false; String detail;
      xSemaphoreTake(lock,portMAX_DELAY);
      if (pending) { pending=false; run=true; }
      if (detailPending) { detail=detailKey; detailPending=false; }
      xSemaphoreGive(lock);
      if (run) { lastAttempt=millis(); sync(); lastAttempt=millis(); }
      if (detail.length()) fetchDetail(detail);
      if (active && WiFi.status()==WL_CONNECTED &&
          due(millis(),lastAttempt+uint32_t(cfg.refreshMinutes)*60000)) {
        lastAttempt=millis(); sync(); lastAttempt=millis();
      }
    }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}
} // namespace
void begin(bool sdPresent) {
  lock=xSemaphoreCreateMutex();
  if (sdPresent && loadConfig()) { setState(State::Offline,"Connect Wi-Fi"); loadCache(); }
  else if (!sdPresent) setState(State::ConfigError,"SD missing");
  if (xTaskCreatePinnedToCore(worker,"jira",12288,nullptr,1,&workerHandle,0)!=pdPASS)
    setState(State::Error,"Jira task unavailable");
}
void setActive(bool value) {
  active=value;
  xSemaphoreTake(lock,portMAX_DELAY);
  bool shouldSync=value && cfg.enabled && WiFi.status()==WL_CONNECTED &&
                  (!lastAttempt || data.state==State::Offline);
  xSemaphoreGive(lock);
  if (shouldSync) { setState(State::Loading,"Connecting to Jira"); refresh(); }
  if (value && workerHandle) xTaskNotifyGive(workerHandle);
}
void refresh() {
  xSemaphoreTake(lock,portMAX_DELAY); pending=true; xSemaphoreGive(lock);
}
void requestDetail(const String& key) {
  xSemaphoreTake(lock,portMAX_DELAY);
  bool needed=true;
  for (uint8_t i=0;i<data.count;i++) if (data.issues[i].key==key &&
      data.issues[i].description.length() &&
      !data.issues[i].description.startsWith("Description unavailable")) needed=false;
  if (needed) { detailKey=key; detailPending=true; }
  xSemaphoreGive(lock);
}
void copy(Snapshot& out) {
  xSemaphoreTake(lock,portMAX_DELAY); out=data; xSemaphoreGive(lock);
}
uint8_t boardCount() { return cfg.boardCount; }
String boardName(uint8_t index) { return index < cfg.boardCount ? cfg.boards[index].name : String(); }
bool boardEnabled(uint8_t index) { return index < cfg.boardCount && cfg.boards[index].enabled; }
bool defaultNewestFirst() { return cfg.newestFirst; }
uint32_t revision() { xSemaphoreTake(lock,portMAX_DELAY); uint32_t r=stateRevision; xSemaphoreGive(lock); return r; }
} // namespace jira
