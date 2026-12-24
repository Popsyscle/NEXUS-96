#include <cassert>
#include <iostream>
#include "NEXUS96.ino"
static std::string cmd(const char* x,int expected=200){char b[600];strcpy(b,x);assert(execute(b,reply)==expected);return reply.data;}
static void tick(unsigned dt=45){delay(dt);loop();}
static void beginRun(){cmd("hid run");assert(nxhid::phase==nxhid::COUNTDOWN);tick(3001);assert(nxhid::phase==nxhid::RUNNING);}
static void complete(){for(int i=0;i<600&&nxhid::phase==nxhid::RUNNING;i++)tick();assert(nxhid::phase==nxhid::DONE);}
int main(){setup();assert(Keyboard.started&&Keyboard.typed.empty());
 cmd("hid init");cmd("hid init");assert(cmd("df").find("4 / 12")!=std::string::npos);assert(cmd("hid preview").find("nexus keyboard test 0123456789")!=std::string::npos);assert(Keyboard.typed.empty());
 cmd("hid run",400);cmd("hid arm");tick(31000);assert(nxhid::phase==nxhid::EXPIRED&&Keyboard.typed.empty());cmd("hid run",400);
 cmd("hid arm");cmd("hid run");tick(2000);assert(Keyboard.typed.empty());cmd("hid cancel");tick(4000);assert(nxhid::phase==nxhid::CANCELLED&&Keyboard.typed.empty());
 cmd("hid arm");beginRun();assert(Keyboard.typed.empty());complete();assert(Keyboard.typed=="nexus keyboard test 0123456789");cmd("hid run",400);
 Keyboard.typed.clear();cmd("write /hid/order.txt\ndigits.hid\nhello.hid");assert(cmd("hid preview").find("0123456789nexus keyboard test ")!=std::string::npos);cmd("hid arm");cmd("write /hid/order.txt hello.hid");beginRun();complete();assert(Keyboard.typed=="0123456789nexus keyboard test ");
 Keyboard.typed.clear();cmd("hid arm");beginRun();tick();cmd("hid cancel");assert(nxhid::phase==nxhid::CANCELLED);auto n=Keyboard.typed.size();tick(1000);assert(Keyboard.typed.size()==n);
 cmd("hid arm");cmd("hid cancel");cmd("hid run",400);tick(500);assert(Keyboard.typed.size()==n);
 cmd("hid arm");cmd("write /hid/hello.hid\nHELLO\nENTER");cmd("hid arm",400);cmd("hid run",400);tick(500);assert(Keyboard.typed.size()==n);
 cmd("write /hid/order.txt ../hello.hid");cmd("hid preview",400);cmd("write /hid/order.txt hello.hid");cmd("write /hid/hello.hid ALPHABET");cmd("hid init");assert(cmd("cat /hid/hello.hid")=="ALPHABET");
 cmd("hid arm");Keyboard.fail=true;beginRun();tick();assert(nxhid::phase==nxhid::FAILED);Keyboard.fail=false;
 station=true;cmd("hid arm",400);station=false;
 cmd("net set Lab");cmd("net password\nExampleOnly123");cmd("hid arm");cmd("hid run");cmd("net test");assert(nxhid::phase==nxhid::CANCELLED);cmd("hid arm",400);tick(501);assert(apReady);assert(!jobPending);
 cmd("hid arm");cmd("hid run");nxhid::setup();tick(4000);assert(nxhid::phase==nxhid::IDLE);
 std::cout<<"PASS HID fixed-text lab: idle, init, preview, arm/run, countdown, expiry, order, snapshot, cancellation, invalid opcode/path, preserved files, write failure, STA restriction, network cancellation, reset (mock hardware)\n";
}
