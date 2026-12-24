#pragma once
#include <Keyboard.h>
#include "FileSystem.h"

// A deliberately bounded USB keyboard test tool. No arbitrary text, shell commands,
// control keys, modifiers, host command execution, or on-boot execution.
namespace nxhid {
constexpr unsigned MAX_ACTIONS=16;
constexpr unsigned long ARM_MS=30000, RUN_MS=20000, COUNTDOWN_MS=3000, CHAR_MS=45;
enum Op : uint8_t { HELLO=1, DIGITS, ALPHABET, SPACE, PAUSE };
struct Plan { Op op[MAX_ACTIONS]={}; unsigned n=0; };
static Plan selected;
enum Phase { IDLE, ARMED, COUNTDOWN, RUNNING, DONE, CANCELLED, EXPIRED, FAILED };
static Phase phase=IDLE;
static unsigned long phaseAt=0, lastAt=0;
static unsigned step=0, pos=0;
inline const char* text(Op op){switch(op){case HELLO:return "nexus keyboard test";case DIGITS:return "0123456789";case ALPHABET:return "abcdefghijklmnopqrstuvwxyz";case SPACE:return " ";default:return "";}}
inline const char* label(Op op){switch(op){case HELLO:return "HELLO";case DIGITS:return "DIGITS";case ALPHABET:return "ALPHABET";case SPACE:return "SPACE";default:return "PAUSE";}}
inline bool parseOp(const char* s,Op& op){for(unsigned i=HELLO;i<=PAUSE;i++)if(!strcmp(s,label((Op)i))){op=(Op)i;return true;}return false;}
inline bool validName(const char* n){size_t k=strlen(n);return k>=5&&k<=28&&!strcmp(n+k-4,".hid")&&strspn(n,"abcdefghijklmnopqrstuvwxyz0123456789-_")==k-4;}
inline const char* loadPlan(Plan& plan){
  Plan result; nxfs::Entry manifest,recipe;
  if(nxfs::find(EEPROM,"/hid/order.txt",manifest)<0||manifest.kind!=1)return "ERROR missing /hid/order.txt; use hid init";
  unsigned files=0;
  for(char* p=manifest.data;*p;){char* q=strchr(p,'\n');if(q)*q=0;char* name=nx::trim(p);
    if(*name){if(!validName(name)||++files>6)return "ERROR order: up to 6 local .hid names, one per line";
      char path[nxfs::PATH];snprintf(path,sizeof(path),"/hid/%s",name);
      if(nxfs::find(EEPROM,path,recipe)<0||recipe.kind!=1)return "ERROR recipe not found";
      unsigned before=result.n;
      for(char* a=recipe.data;*a;){char* b=strchr(a,'\n');if(b)*b=0;char* instr=nx::trim(a);
        if(*instr){Op op;if(!parseOp(instr,op))return "ERROR unsupported HID test instruction";if(result.n>=MAX_ACTIONS)return "ERROR HID plan exceeds 16 instructions";result.op[result.n++]=op;}
        if(!b)break;a=b+1;
      }
      if(result.n==before)return "ERROR empty HID recipe";
    }
    if(!q)break;p=q+1;
  }
  if(!result.n)return "ERROR empty HID order";
  plan=result;return nullptr;
}
inline void preview(const Plan& plan,nx::Output& o){o.line("HID local keyboard test, no control keys.");for(unsigned i=0;i<plan.n;i++){o.number(i+1);o.add(". ");o.line(label(plan.op[i]));}o.add("Text: ");for(unsigned i=0;i<plan.n;i++)o.add(text(plan.op[i]));o.add("\n");}
inline void setup(){Keyboard.begin();phase=IDLE;selected.n=0;}
inline void finish(Phase p){if(phase==RUNNING)Keyboard.releaseAll();phase=p;selected.n=0;}
inline void cancel(){if(phase==ARMED||phase==COUNTDOWN||phase==RUNNING)finish(CANCELLED);}
inline const char* status(){switch(phase){case ARMED:return "ARMED: hid run within 30 s; focus a blank text editor yourself";case COUNTDOWN:return "COUNTDOWN: fixed keyboard test starts in 3 s; hid cancel to stop";case RUNNING:return "RUNNING: fixed test text only; hid cancel to stop";case DONE:return "DONE: reports sent; verify text in editor";case CANCELLED:return "CANCELLED";case EXPIRED:return "EXPIRED";case FAILED:return "FAILED: keyboard write failed";default:return "IDLE: no typing";}}
inline bool arm(const Plan& plan){if(phase==RUNNING||phase==COUNTDOWN)return false;selected=plan;phase=ARMED;phaseAt=millis();step=pos=0;return true;}
inline bool start(){if(phase!=ARMED)return false;if(millis()-phaseAt>=ARM_MS){finish(EXPIRED);return false;}phase=COUNTDOWN;phaseAt=millis();return true;}
inline void tick(){unsigned long now=millis();
 if(phase==ARMED){if(now-phaseAt>=ARM_MS)finish(EXPIRED);return;}
 if(phase==COUNTDOWN){if(now-phaseAt>=COUNTDOWN_MS){phase=RUNNING;phaseAt=lastAt=now;}return;}
 if(phase!=RUNNING)return;
 if(now-phaseAt>=RUN_MS){finish(EXPIRED);return;}
 if(step>=selected.n){finish(DONE);return;}
 Op op=selected.op[step];if(op==PAUSE){if(now-lastAt>=300){step++;pos=0;lastAt=now;}return;}
 if(now-lastAt<CHAR_MS)return;
 const char* s=text(op);if(!s[pos]){step++;pos=0;return;}
 // Only immutable test strings can reach this call. No user-supplied bytes.
 if(Keyboard.write((uint8_t)s[pos])!=1){finish(FAILED);return;}pos++;lastAt=now;
}
inline int initFiles(nx::Output& o){
 const char* paths[]={"/hid","/hid/hello.hid","/hid/digits.hid","/hid/order.txt"};
 const char* contents[]={"","HELLO\nSPACE\nPAUSE","DIGITS","hello.hid\ndigits.hid"};
 unsigned need=0,used=0;nxfs::Entry e;
 for(unsigned i=0;i<nxfs::COUNT;i++)if(nxfs::read(EEPROM,i,e))used++;
 for(unsigned i=0;i<4;i++){if(nxfs::find(EEPROM,paths[i],e)<0)need++;else if(e.kind!=(i==0?2:1)){o.line("ERROR existing path has wrong type");return 400;}}
 if(need>nxfs::COUNT-used){o.line("ERROR not enough records; use df. Nothing written.");return 400;}
 for(unsigned i=0;i<4;i++)if(nxfs::find(EEPROM,paths[i],e)<0&&!nxfs::put(EEPROM,paths[i],i==0?2:1,contents[i])){o.line("ERROR write failed; check files. Existing files not replaced.");return 500;}
 o.line("HID examples ready. Existing files retained. Use hid preview.");return 200;
}
inline int command(const char* cmd,const char* body,nx::Output& o,bool networkBusy){
 if(strcmp(cmd,"hid")&&strncmp(cmd,"hid ",4))return -1;
 if(body){o.line("ERROR HID takes no request body");return 400;}
 if(!strcmp(cmd,"hid")||!strcmp(cmd,"hid help")){o.line("hid init | list | preview | arm | run | status | cancel");o.line("Order: /hid/order.txt (local .hid names, one per line)");o.line("Test instructions: HELLO DIGITS ALPHABET SPACE PAUSE");o.line("Open blank text editor yourself. Arm then run; fixed test text only.");return 200;}
 if(!strcmp(cmd,"hid status")){o.line(status());return 200;}
 if(!strcmp(cmd,"hid cancel")){cancel();o.line(status());return 200;}
 if(!strcmp(cmd,"hid run")){if(networkBusy||!start()){o.line("ERROR use hid arm first; AP mode required, no network job pending");return 400;}o.line(status());return 200;}
 if(!strcmp(cmd,"hid init"))return initFiles(o);
 if(!strcmp(cmd,"hid list")){if(!nxfs::dir(EEPROM,"/hid")){o.line("ERROR use hid init");return 404;}nxfs::ls(EEPROM,"/hid",o);return 200;}
 if(!strcmp(cmd,"hid preview")||!strcmp(cmd,"hid arm")){bool activate=!strcmp(cmd,"hid arm");if(activate&&phase==ARMED)cancel();Plan plan;const char* error=loadPlan(plan);if(error){o.line(error);return 400;}if(activate&&(networkBusy||!arm(plan))){o.line("ERROR network busy, STA mode or test already running");return 400;}preview(plan,o);if(activate)o.line(status());return 200;}
 o.line("ERROR use hid help");return 400;
}
}
