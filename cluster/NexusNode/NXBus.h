#pragma once
#include <Arduino.h>
#include <string.h>
namespace nxbus {
constexpr uint8_t MAGIC=0x96, VERSION=1, FIRST=0x30, NODES=8, SIZE=25, CHUNK=16;
constexpr uint16_t CAP=432;
enum Op:uint8_t { PING=1, LED=2, OPEN_READ=3, READ=4, OPEN_WRITE=5, WRITE=6, COMMIT=7, CALC=8 };
enum Status:uint8_t { OK=0, BAD=1, EMPTY=2, IO=3, RANGE=4 };
struct Packet { uint8_t b[SIZE]={}; };
inline uint16_t crc(const uint8_t* p,size_t n){
  uint16_t c=0xffff; while(n--){c^=(uint16_t)*p++<<8;for(uint8_t j=0;j<8;j++)c=(c&0x8000)?(uint16_t)((c<<1)^0x1021):(uint16_t)(c<<1);}return c;
}
inline uint16_t u16(const uint8_t* p){return (uint16_t)p[0]|((uint16_t)p[1]<<8);}
inline void put16(uint8_t* p,uint16_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
inline Packet make(uint8_t seq,uint8_t op,uint8_t slot,uint16_t offset,uint8_t n=0,const uint8_t* data=nullptr){
  Packet p;p.b[0]=MAGIC;p.b[1]=seq;p.b[2]=op;p.b[3]=slot;put16(p.b+4,offset);p.b[6]=n;
  if(data&&n<=CHUNK)memcpy(p.b+7,data,n);
  put16(p.b+23,crc(p.b,23));return p;
}
inline bool valid(const Packet& p){return p.b[0]==MAGIC&&p.b[6]<=CHUNK&&u16(p.b+23)==crc(p.b,23);}
}
