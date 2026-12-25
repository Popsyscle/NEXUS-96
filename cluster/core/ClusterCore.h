#pragma once
#include <Wire.h>
#include "NXBus.h"
#include "FileSystem.h"
// Included after ShellFS.h via the v0.12.2 core. No bus access at boot.
namespace nxcluster {
using namespace nxbus;
static bool started=false;static uint8_t sequence=0;
inline bool exchange(uint8_t id,uint8_t op,uint8_t slot,uint16_t offset,Packet& out,const uint8_t* data=nullptr,uint8_t n=0){
  if(id<1||id>NODES||n>CHUNK)return false;
  if(!started){Wire.begin();Wire.setClock(100000);started=true;}
  uint8_t addr=FIRST+id-1; if(++sequence==0)++sequence;
  Packet p=make(sequence,op,slot,offset,n,data);
  Wire.beginTransmission(addr);Wire.write(p.b,SIZE);if(Wire.endTransmission()!=0)return false;
  unsigned long begin=millis(),limit=op==COMMIT?3500UL:250UL;
  do{
    delay(5);Packet r;size_t got=Wire.requestFrom(addr,(size_t)SIZE);uint8_t i=0;
    while(Wire.available()){int v=Wire.read();if(i<SIZE)r.b[i++]=(uint8_t)v;}
    if(got==SIZE&&i==SIZE&&valid(r)&&r.b[1]==sequence&&r.b[2]==op&&u16(r.b+4)==offset){out=r;return true;}
  }while(millis()-begin<limit);
  return false;
}
inline bool ping(uint8_t id){Packet r;return exchange(id,PING,0,0,r)&&r.b[3]==OK&&r.b[6]==5&&r.b[7]==VERSION&&r.b[8]==id&&r.b[9]==2&&u16(r.b+10)==CAP;}
inline bool ok(uint8_t id,uint8_t op,uint8_t slot,uint16_t off,Packet& r,const uint8_t* p=nullptr,uint8_t n=0){return exchange(id,op,slot,off,r,p,n)&&r.b[3]==OK;}
inline bool save(uint8_t id,uint8_t slot,const char* text){
  size_t len=strlen(text);if(len>CAP||slot>1||!ping(id))return false;
  Packet r;const uint8_t* p=(const uint8_t*)text;if(!ok(id,OPEN_WRITE,slot,len,r))return false;
  for(uint16_t i=0;i<len;i+=CHUNK){uint8_t n=(len-i)>CHUNK?CHUNK:len-i;if(!ok(id,WRITE,slot,i,r,p+i,n))return false;}
  return ok(id,COMMIT,slot,crc(p,len),r);
}
inline bool load(uint8_t id,uint8_t slot,char* text){
  text[0]=0;if(slot>1||!ping(id))return false;Packet r;
  if(!ok(id,OPEN_READ,slot,0,r)||r.b[6]!=2)return false;uint16_t len=u16(r.b+7);if(len>CAP)return false;
  for(uint16_t i=0;i<len;i+=CHUNK){uint8_t n=(len-i)>CHUNK?CHUNK:len-i;
    if(!ok(id,READ,slot,i,r)||r.b[6]!=n){text[0]=0;return false;}memcpy(text+i,r.b+7,n);}
  text[len]=0;return strlen(text)==len;
}
inline int error(nx::Output& o,const char* s){o.line(s);return 400;}
inline int command(char* cmd,const char* body,nx::Output& o){
  if(strcmp(cmd,"nodes")&&strcmp(cmd,"cluster")&&strncmp(cmd,"cluster ",8)&&strcmp(cmd,"node")&&strncmp(cmd,"node ",5))return -1;
  if(body)return error(o,"ERROR use one line");
  if(!strcmp(cmd,"cluster help")||!strcmp(cmd,"node")||!strcmp(cmd,"cluster")){
    o.line("nodes | cluster info | cluster top (presence only)");
    o.line("node info ID | node ping ID | node led ID on/off | node calc ID A OP B");
    o.line("node save ID SLOT /path | node cat ID SLOT | node load ID SLOT /path");
    o.line("IDs 1..8; slots 0..1; max 432 text bytes per slot.");return 200;
  }
  if(!strcmp(cmd,"nodes")||!strcmp(cmd,"cluster info")||!strcmp(cmd,"cluster top")){
    unsigned count=0;o.line("core RA4M1 ONLINE");
    for(uint8_t id=1;id<=NODES;id++)if(ping(id)){count++;o.add("node ");o.number(id);o.line(" AVR ONLINE");}
    o.add("Nodes online: ");o.number(count);o.add("\nPhysical SRAM total (not shared): ");o.number(32+2*count);
    o.add(" KiB\nEEPROM physical total: ");o.number(8+count);o.add(" KiB\nExtra file slots: ");o.number(2*count);
    o.add(" x 432 B\n");return 200;
  }
  if(strncmp(cmd,"node ",5))return error(o,"ERROR use cluster help");
  char* verb=nx::trim(cmd+5);char* a=nx::splitWord(verb);char* rest=nx::splitWord(a);long id;
  if(!nx::number(a,1,NODES,id))return error(o,"ERROR ID 1..8");
  if(!strcmp(verb,"ping")||!strcmp(verb,"info")){
    if(*rest)return error(o,"ERROR unexpected argument");
    if(!ping(id))return error(o,"ERROR node offline/incompatible");
    o.line(!strcmp(verb,"ping")?"PONG":"UNO R3 / AVR 16 MHz / 2 KiB SRAM / 1 KiB EEPROM / 2 x 432 B");return 200;
  }
  Packet r;
  if(!strcmp(verb,"led")){
    if(strcmp(rest,"on")&&strcmp(rest,"off"))return error(o,"ERROR use on/off");
    if(!ping(id)||!ok(id,LED,0,!strcmp(rest,"on"),r))return error(o,"ERROR node unavailable");o.line("OK");return 200;
  }
  if(!strcmp(verb,"calc")){
    char* op=nx::splitWord(rest);char* rhs=nx::splitWord(op);long x,y;
    if(!nx::number(rest,-32768,32767,x)||!nx::number(rhs,-32768,32767,y)||strlen(op)!=1||!strchr("+-*/",*op))return error(o,"ERROR use A +|-|*|/ B");
    uint8_t data[5];put16(data,(uint16_t)x);put16(data+2,(uint16_t)y);data[4]=*op;
    if(!ping(id)||!ok(id,CALC,0,0,r,data,5)||r.b[6]!=2)return error(o,"ERROR offline or arithmetic range");o.number((int16_t)u16(r.b+7));o.add("\n");return 200;
  }
  bool saving=!strcmp(verb,"save"),loading=!strcmp(verb,"load"),reading=!strcmp(verb,"cat");
  if(!saving&&!loading&&!reading)return error(o,"ERROR use cluster help");
  char* path=nx::splitWord(rest);long slot;if(!nx::number(rest,0,1,slot))return error(o,"ERROR SLOT 0..1");
  if(reading){if(*path)return error(o,"ERROR unexpected path");char text[CAP+1];if(!load(id,slot,text))return error(o,"ERROR slot empty/corrupt or node offline");o.line(text);return 200;}
  if(!nxfs::validPath(path)||strncmp(path,"/home/",6)&&strncmp(path,"/usr/apps/",10)&&strncmp(path,"/usr/scripts/",13))return error(o,"ERROR absolute path in /home, /usr/apps or /usr/scripts");
  nxfs::Entry e;
  if(saving){if(nxfs::find(EEPROM,path,e)<0||e.kind!=1)return error(o,"ERROR local file missing");if(!save(id,slot,e.data))return error(o,"ERROR node write failed; local file preserved");o.line("OK saved to node; local file unchanged");return 200;}
  if(nxfs::find(EEPROM,path,e)>=0)return error(o,"ERROR destination exists");
  if(!load(id,slot,e.data))return error(o,"ERROR slot empty/corrupt or node offline");
  if(!nxfs::put(EEPROM,path,1,e.data))return error(o,"ERROR local storage full or parent missing");
  o.line("OK copied to local filesystem");return 200;
}
}
