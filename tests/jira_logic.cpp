#include "jira_logic.h"
#include "keyboard_navigation.h"
#include <ArduinoJson.h>
#include <cassert>
#include <string>
#include <vector>

struct Issue { std::string key; unsigned boards; std::string category; };
struct KeyState {
  bool fn=false, esc=false, enter=false, backspace=false, tab=false;
  bool up=false, down=false, left=false, right=false;
  std::vector<uint8_t> hid_keys;
  std::vector<char> word;
};
int main() {
  const char* page1 = R"({"isLast":false,"nextPageToken":"p2","issues":[{"key":"ADV-1","fields":{"status":{"statusCategory":{"key":"new"}}}},{"key":"ADV-2","fields":{"status":{"statusCategory":{"key":"indeterminate"}}}}]})";
  const char* page2 = R"({"isLast":true,"issues":[{"key":"ADV-1","fields":{"status":{"statusCategory":{"key":"new"}}}},{"key":"ADV-3","fields":{"status":{"statusCategory":{"key":"done"}}}}]})";
  std::vector<Issue> issues;
  std::string token;
  for (unsigned board=0; board<2; ++board) {
    DynamicJsonDocument doc(2048);
    assert(!deserializeJson(doc, board ? page2 : page1));
    for (JsonObjectConst raw : doc["issues"].as<JsonArrayConst>()) {
      const char* key=raw["key"] | "";
      int found=jira_logic::findIssue(issues.size(),key,[&](unsigned i){ return issues[i].key.c_str(); });
      if (found >= 0) issues[found].boards |= 1u << board;
      else issues.push_back({key,1u << board,raw["fields"]["status"]["statusCategory"]["key"] | ""});
    }
    if (!board) {
      const char* next=doc["nextPageToken"] | "";
      assert(jira_logic::nextPage(doc["isLast"] | false,next,"",1,16,issues.size(),40));
      token=next;
    } else assert(!jira_logic::nextPage(doc["isLast"] | false,"","p2",2,16,issues.size(),40));
  }
  assert(issues.size()==3);
  assert(issues[0].boards==3 && issues[1].boards==1 && issues[2].boards==2);
  assert(jira_logic::matchesCategory(issues[0].category.c_str(),1));
  assert(jira_logic::matchesCategory(issues[1].category.c_str(),2));
  assert(jira_logic::matchesCategory(issues[2].category.c_str(),3));
  assert(jira_logic::matchesCategory("in-flight",2));
  assert(jira_logic::matchesCategory("completed",3));
  assert(!jira_logic::matchesCategory(issues[2].category.c_str(),1));
  assert(!jira_logic::nextPage(false,"p2","p2",2,16,3,40));
  assert(!jira_logic::nextPage(false,"p3","p2",16,16,3,40));
  assert(!jira_logic::nextPage(false,"p3","p2",3,16,40,40));
  assert(jira_logic::fairPageSize(10,40,2)==10);
  assert(jira_logic::fairPageSize(10,40,8)==5);
  assert(jira_logic::retryable(429) && jira_logic::retryable(503));
  assert(!jira_logic::retryable(500) && !jira_logic::retryable(404));
  assert(jira_logic::authenticationFailure(401) && jira_logic::authenticationFailure(403));
  assert(!jira_logic::authenticationFailure(429));
  assert(keyboard_navigation::step(true,false,false,false,std::string()) == -1);
  assert(keyboard_navigation::step(false,true,false,false,std::string()) == 1);
  assert(keyboard_navigation::step(false,false,false,false,std::string(";")) == -1);
  assert(keyboard_navigation::step(false,false,false,false,std::string(".")) == 1);
  assert(keyboard_navigation::select(0,3,-1) == 2);
  assert(keyboard_navigation::select(2,3,1) == 0);
  assert(keyboard_navigation::back(true,false,std::string()));
  assert(keyboard_navigation::back(false,true,std::string()));
  assert(keyboard_navigation::back(false,false,std::string(1,char(96))));
  assert(!keyboard_navigation::back(false,false,std::string("a")));
  KeyState first, second;
  first.word={'a'}; second.word={'b'};
  assert(keyboard_navigation::signature(first) != keyboard_navigation::signature(second));
  first.word.clear(); second.word.clear();
  first.fn=second.fn=true; first.up=true; second.down=true;
  assert(keyboard_navigation::signature(first) != keyboard_navigation::signature(second));
}
