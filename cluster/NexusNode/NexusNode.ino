// NEXUS-96 v0.13-dev / UNO R3 ATmega328P node
#include <Wire.h>
#include <EEPROM.h>
#include "NXBus.h"
using namespace nxbus;
#define NX_NODE_ID 1 // change to 2, 3...8 for each extra board
static_assert(NX_NODE_ID>=1&&NX_NODE_ID<=8,"Node ID must be 1..8");
static volatile bool pending=false;
static Packet inbox, outgoing;
static uint8_t stage[CAP];
static uint16_t len=0,pos=0;
static uint8_t selected=0,mode=0;
static bool loadSlot(uint8_t slot){
  if(slot>1||EEPROM.length()<1024)return false;
  unsigned a=slot*512; if(EEPROM.read(a)!=0x4e||EEPROM.read(a+1)!=0x43)return false;
  len=EEPROM.read(a+2)|((uint16_t)EEPROM.read(a+3)<<8);
  if(len>CAP)return false;
  for(uint16_t i=0;i<len;i++)stage[i]=EEPROM.read(a+6+i);
  return crc(stage,len)==(EEPROM.read(a+4)|((uint16_t)EEPROM.read(a+5)<<8));
}
static bool storeSlot(){
  if(EEPROM.length()<1024||selected>1||pos!=len)return false;
  unsigned a=selected*512;uint16_t c=crc(stage,len);
  EEPROM.update(a,0);EEPROM.update(a+1,0x43);
  EEPROM.update(a+2,len&255);EEPROM.update(a+3,len>>8);
  EEPROM.update(a+4,c&255);EEPROM.update(a+5,c>>8);
  for(uint16_t i=0;i<len;i++)EEPROM.update(a+6+i,stage[i]);
  EEPROM.update(a,0x4e);
  return loadSlot(selected);
}
static void receive(int n){
  Packet p;uint8_t i=0;while(Wire.available()){int v=Wire.read();if(i<SIZE)p.b[i++]=(uint8_t)v;}
  if(n==SIZE&&i==SIZE&&!pending&&valid(p)){inbox=p;pending=true;}
}
static void request(){Wire.write(outgoing.b,SIZE);}
static Packet process(const Packet& p){
  uint8_t op=p.b[2],slot=p.b[3],n=p.b[6],status=OK,outN=0,data[CHUNK]={};
  uint16_t off=u16(p.b+4);
  switch(op){
  case PING: data[0]=VERSION;data[1]=NX_NODE_ID;data[2]=2;put16(data+3,CAP);outN=5;break;
  case LED: if(off>1){status=RANGE;break;}digitalWrite(LED_BUILTIN,off?HIGH:LOW);break;
  case OPEN_READ: mode=0;if(!loadSlot(slot)){status=EMPTY;break;}selected=slot;mode=1;put16(data,len);outN=2;break;
  case READ: if(mode!=1||slot!=selected||off>len){status=BAD;break;}
    outN=(uint8_t)((len-off)>CHUNK?CHUNK:(len-off));memcpy(data,stage+off,outN);break;
  case OPEN_WRITE: mode=0;if(slot>1||off>CAP){status=RANGE;break;}selected=slot;len=off;pos=0;mode=2;break;
  case WRITE: if(mode!=2||slot!=selected||off!=pos||!n||n>len-pos){status=BAD;break;}
    memcpy(stage+pos,p.b+7,n);pos+=n;break;
  case COMMIT: if(mode!=2||slot!=selected||pos!=len||off!=crc(stage,len)){status=BAD;break;}
    status=storeSlot()?OK:IO;mode=0;break;
  case CALC: {
    if(n!=5){status=BAD;break;}int32_t a=(int16_t)u16(p.b+7),b=(int16_t)u16(p.b+9),r=0;
    switch(p.b[11]){case '+':r=a+b;break;case '-':r=a-b;break;case '*':r=a*b;break;case '/':if(!b)status=RANGE;else r=a/b;break;default:status=BAD;}
    if(r<-32768||r>32767)status=RANGE;
    if(status==OK){put16(data,(uint16_t)r);outN=2;}break;}
  default:status=BAD;
  }
  return make(p.b[1],op,status,off,outN,data);
}
void setup(){
  pinMode(LED_BUILTIN,OUTPUT);digitalWrite(LED_BUILTIN,LOW);
  Wire.begin((uint8_t)(FIRST+NX_NODE_ID-1));Wire.onReceive(receive);Wire.onRequest(request);
}
void loop(){
  Packet p;noInterrupts();bool ready=pending;if(ready){p=inbox;pending=false;}interrupts();
  if(ready){Packet result=process(p);noInterrupts();outgoing=result;interrupts();}
}
