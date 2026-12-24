#pragma once
#include "Core.h"
namespace nxcred {
// 4 x 26 bytes unused after the 480-byte payload of each legacy slot.
// This does not overlap legacy files or the new filesystem. No encryption.
constexpr unsigned PAD=nx::SLOT_SIZE-6-nx::MAX_SOURCE;
constexpr unsigned N=100;
static_assert(PAD*nx::SLOT_COUNT>=N,"credentials need reserved EEPROM padding");
inline unsigned address(unsigned i){return (i/PAD)*nx::SLOT_SIZE+6+nx::MAX_SOURCE+i%PAD;}
struct Record {char ssid[33]={};char pass[64]={};};
inline bool valid(const char* s,const char* p){size_t n=strlen(s),m=strlen(p);if(!n||n>32||m<8||m>63)return false;for(;*s;s++)if((unsigned char)*s<32||(unsigned char)*s==127)return false;for(;*p;p++)if((unsigned char)*p<32||(unsigned char)*p>126)return false;return true;}
template<class E> bool load(E& e,Record& r){r=Record();if(e.length()<2048)return false;uint8_t b[N];for(unsigned i=0;i<N;i++)b[i]=e.read(address(i));if(b[0]!=0xC9||!b[1]||b[1]>32||b[2]<8||b[2]>63||nx::checksum(b+1,97)!=(uint16_t)(b[98]|(b[99]<<8)))return false;memcpy(r.ssid,b+3,b[1]);memcpy(r.pass,b+35,b[2]);return strlen(r.ssid)==b[1]&&strlen(r.pass)==b[2]&&valid(r.ssid,r.pass);}
template<class E> bool save(E& e,const char* ssid,const char* pass){if(e.length()<2048||!valid(ssid,pass))return false;Record old;if(load(e,old)&&!strcmp(old.ssid,ssid)&&!strcmp(old.pass,pass))return true;uint8_t b[N]={};b[0]=0xC9;b[1]=strlen(ssid);b[2]=strlen(pass);memcpy(b+3,ssid,b[1]);memcpy(b+35,pass,b[2]);uint16_t crc=nx::checksum(b+1,97);b[98]=crc;b[99]=crc>>8;e.update(address(0),0);for(unsigned i=1;i<N;i++)e.update(address(i),b[i]);e.update(address(0),b[0]);Record check;return load(e,check)&&!strcmp(check.ssid,ssid)&&!strcmp(check.pass,pass);}
template<class E> bool forget(E& e){if(e.length()<2048)return false;for(unsigned i=0;i<N;i++)e.update(address(i),0);Record r;return !load(e,r);}
}
