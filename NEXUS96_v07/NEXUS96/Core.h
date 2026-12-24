#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

namespace nx {
constexpr size_t MAX_SOURCE=480, SLOT_SIZE=512, SLOT_COUNT=4, MAX_LINES=64;
constexpr unsigned MAX_STEPS=512;
struct Output {
  char data[2048]; size_t n;
  Output():n(0){data[0]=0;}
  void clear(){n=0;data[0]=0;}
  void add(const char* s){size_t k=strlen(s);if(k>sizeof(data)-1-n)k=sizeof(data)-1-n;memcpy(data+n,s,k);n+=k;data[n]=0;}
  void number(long v){char b[24];snprintf(b,sizeof(b),"%ld",v);add(b);}
  void line(const char* s){add(s);add("\n");}
};
inline bool number(const char* s,long lo,long hi,long& v){if(!s||!*s)return false; bool neg=*s=='-'; if(neg||*s=='+')++s;if(!*s)return false;int base=10;if(s[0]=='0'&&(s[1]=='b'||s[1]=='B')){base=2;s+=2;}else if(s[0]=='0'&&(s[1]=='x'||s[1]=='X')){base=16;s+=2;}if(!*s)return false;long r=0;for(;*s;++s){int d=*s>='0'&&*s<='9'?*s-'0':*s>='a'&&*s<='f'?*s-'a'+10:*s>='A'&&*s<='F'?*s-'A'+10:-1;if(d<0||d>=base||r>(1000000-d)/base)return false;r=r*base+d;}v=neg?-r:r;return v>=lo&&v<=hi;}
inline char* trim(char* p){while(*p&&isspace((unsigned char)*p))++p;size_t n=strlen(p);while(n&&isspace((unsigned char)p[n-1]))p[--n]=0;return p;}
inline uint16_t checksum(const uint8_t* p,size_t n){uint16_t c=0xffff;for(size_t i=0;i<n;++i){c^=(uint16_t)p[i]<<8;for(int j=0;j<8;++j)c=(c&0x8000)?(uint16_t)((c<<1)^0x1021):(uint16_t)(c<<1);}return c;}
// Portable storage layer; EEPROM-like object must provide length, read, update.
template<class E> bool save(E& e,unsigned slot,const char* text){size_t n=strlen(text);if(slot>=SLOT_COUNT||n>MAX_SOURCE||e.length()<SLOT_COUNT*SLOT_SIZE)return false;size_t a=slot*SLOT_SIZE;uint16_t crc=checksum((const uint8_t*)text,n);e.update(a,0);e.update(a+1,0x58);e.update(a+2,(uint8_t)n);e.update(a+3,(uint8_t)(n>>8));e.update(a+4,(uint8_t)crc);e.update(a+5,(uint8_t)(crc>>8));for(size_t i=0;i<n;++i)e.update(a+6+i,(uint8_t)text[i]);e.update(a,0x4e);return true;}
template<class E> bool load(E& e,unsigned slot,char* out){out[0]=0;if(slot>=SLOT_COUNT||e.length()<SLOT_COUNT*SLOT_SIZE)return false;size_t a=slot*SLOT_SIZE;if(e.read(a)!=0x4e||e.read(a+1)!=0x58)return false;size_t n=(size_t)e.read(a+2)|((size_t)e.read(a+3)<<8);if(n>MAX_SOURCE)return false;uint16_t crc=(uint16_t)e.read(a+4)|((uint16_t)e.read(a+5)<<8);for(size_t i=0;i<n;++i)out[i]=(char)e.read(a+6+i);out[n]=0;if(strlen(out)!=n||checksum((const uint8_t*)out,n)!=crc){out[0]=0;return false;}return true;}
template<class E> bool erase(E& e,unsigned slot){if(slot>=SLOT_COUNT||e.length()<SLOT_COUNT*SLOT_SIZE)return false;e.update(slot*SLOT_SIZE,0);return true;}
inline bool error(Output& o,unsigned line,const char* msg){o.add("ERROR line ");o.number(line);o.add(": ");o.line(msg);return false;}
// Identifiers are intentionally ASCII and bounded; no dynamic allocation.
inline bool identifier(const char* s){size_t n=strlen(s);if(!n||n>15||!(isalpha((unsigned char)*s)||*s=='_'))return false;for(;*s;s++)if(!(isalnum((unsigned char)*s)||*s=='_'))return false;return true;}
inline char* splitWord(char* s){while(*s&&!isspace((unsigned char)*s))++s;if(*s)*s++=0;return trim(s);}
// Sandboxed accumulator VM. No host commands, filesystem, network or pin access.
// A paused VM retains its actual state, without blocking HTTP or the serial shell.
struct VM {
  char source[MAX_SOURCE+1]={}; uint16_t offsets[MAX_LINES]={};
  struct Variable {char name[16]={}; int32_t value=0;}; Variable vars[16];
  int32_t a=0,mem[16]={}; int comparison=0; bool compared=false,waiting=false,active=false;
  int pending=-1; unsigned count=0,pc=0,steps=0,prints=0;
  int find(const char* name,bool create=false){if(!identifier(name))return -1;for(int i=0;i<16;i++)if(!strcmp(vars[i].name,name))return i;if(create)for(int i=0;i<16;i++)if(!vars[i].name[0]){strcpy(vars[i].name,name);vars[i].value=0;return i;}return -1;}
  bool operand(const char* arg,long& v){if(number(arg,-32768,32767,v))return true;if(*arg=='$')++arg;int i=find(arg);if(i<0)return false;v=vars[i].value;return true;}
  void reset(){active=waiting=false;pending=-1;count=pc=steps=prints=0;a=comparison=0;compared=false;memset(mem,0,sizeof(mem));for(auto& x:vars){x.name[0]=0;x.value=0;}}
  bool fail(Output& o,unsigned line,const char* msg){active=waiting=false;return error(o,line,msg);}
  bool start(const char* text,Output& o){o.clear();if(active){o.line("ERROR VM waiting; use input or cancel");return false;}reset();size_t len=strlen(text);if(len>MAX_SOURCE){o.line("ERROR source too long");return false;}memcpy(source,text,len+1);for(char* p=source;;){if(count==MAX_LINES){o.line("ERROR too many lines");return false;}offsets[count++]=(uint16_t)(p-source);char* q=strchr(p,'\n');if(!q)break;*q=0;p=q+1;}active=true;return advance(o);}
  bool feed(const char* arg,Output& o){o.clear();if(!waiting){o.line("ERROR no VM input pending");return false;}long v;if(!number(arg,-32768,32767,v)){o.line("ERROR input needs integer -32768..32767; try again");return false;}a=v;if(pending>=0)vars[pending].value=a;pending=-1;waiting=false;return advance(o);}
  bool advance(Output& out){while(pc<count){if(++steps>MAX_STEPS){active=waiting=false;out.line("ERROR step limit (512)");return false;}unsigned line=pc+1;char tmp[MAX_SOURCE+1];strcpy(tmp,source+offsets[pc++]);char* c=strchr(tmp,'#');if(c)*c=0;char* op=trim(tmp);if(!*op)continue;char* arg=splitWord(op);for(char* s=op;*s;++s)*s=toupper((unsigned char)*s);long v=0;
    if(!strcmp(op,"HALT")){if(*arg)return fail(out,line,"unexpected argument");active=false;out.line("HALT OK");return true;}
    if(!strcmp(op,"INPUT")){pending=-1;if(*arg){pending=find(arg,true);if(pending<0)return fail(out,line,"invalid variable or variable limit");}waiting=true;out.add("INPUT ");out.add(*arg?arg:"A");out.line(": type input <integer> (or cancel)");return true;}
    if(!strcmp(op,"LET")){char* value=splitWord(arg);if(!operand(value,v))return fail(out,line,"LET name value");int i=find(arg,true);if(i<0)return fail(out,line,"invalid variable or variable limit");vars[i].value=v;continue;}
    if(!strcmp(op,"GET")||!strcmp(op,"PUT")){bool put=!strcmp(op,"PUT");int i=find(arg,put);if(i<0)return fail(out,line,"unknown/invalid variable or variable limit");if(put)vars[i].value=a;else a=vars[i].value;continue;}
    if(!strcmp(op,"PRINT")||!strcmp(op,"BIN")||!strcmp(op,"TEXT")){if(++prints>64)return fail(out,line,"output limit");if(out.n+strlen(arg)+100>=sizeof(out.data))return fail(out,line,"response output limit");if(!strcmp(op,"TEXT")){out.line(arg);continue;}v=a;if(*arg&&!operand(arg,v))return fail(out,line,"invalid operand");if(!strcmp(op,"PRINT")){out.add(*arg?arg:"A");out.add(" = ");out.number(v);out.add("\n");continue;}if(v<0||v>255)return fail(out,line,"BIN needs 0..255");char b[9];for(int i=0;i<8;i++)b[i]=(v&(1<<(7-i)))?'1':'0';b[8]=0;out.line(b);continue;}
    if(!strcmp(op,"NOP")||!strcmp(op,"NEG")){if(*arg)return fail(out,line,"unexpected argument");if(!strcmp(op,"NEG")){if(a==-32768)return fail(out,line,"16-bit overflow");a=-a;}continue;}
    bool branch=!strcmp(op,"JE")||!strcmp(op,"JNE")||!strcmp(op,"JLT")||!strcmp(op,"JGT")||!strcmp(op,"JLE")||!strcmp(op,"JGE");
    if(branch||!strcmp(op,"JMP")||!strcmp(op,"JZ")||!strcmp(op,"JNZ")){if(!number(arg,1,count,v))return fail(out,line,"jump outside source");if(branch&&!compared)return fail(out,line,"CMP required before comparison jump");if(!strcmp(op,"JMP")||(!strcmp(op,"JZ")&&a==0)||(!strcmp(op,"JNZ")&&a!=0)||(!strcmp(op,"JE")&&comparison==0)||(!strcmp(op,"JNE")&&comparison!=0)||(!strcmp(op,"JLT")&&comparison<0)||(!strcmp(op,"JGT")&&comparison>0)||(!strcmp(op,"JLE")&&comparison<=0)||(!strcmp(op,"JGE")&&comparison>=0))pc=(unsigned)v-1;continue;}
    if(!strcmp(op,"STORE")||!strcmp(op,"LOAD")){if(!number(arg,0,15,v))return fail(out,line,"memory cell 0..15");if(!strcmp(op,"STORE"))mem[v]=a;else a=mem[v];continue;}
    if(strcmp(op,"SET")&&strcmp(op,"ADD")&&strcmp(op,"SUB")&&strcmp(op,"MUL")&&strcmp(op,"DIV")&&strcmp(op,"MOD")&&strcmp(op,"CMP"))return fail(out,line,"unknown instruction");
    if(!operand(arg,v))return fail(out,line,"number -32768..32767 or defined variable");
    if(!strcmp(op,"CMP")){comparison=(a>v)-(a<v);compared=true;continue;}
    int64_t r=a;if(!strcmp(op,"SET"))r=v;else if(!strcmp(op,"ADD"))r+=v;else if(!strcmp(op,"SUB"))r-=v;else if(!strcmp(op,"MUL"))r*=v;else {if(v==0)return fail(out,line,"division by zero");if(!strcmp(op,"DIV"))r/=v;else r%=v;}if(r<-32768||r>32767)return fail(out,line,"16-bit overflow");a=(int32_t)r;
  }active=waiting=false;out.line("END OK");return true;}
};
static VM vm;
inline bool run(const char* source,Output& out){return vm.start(source,out);}
static const char* const DEMO="SET 0b00000101\nPRINT\nSUB 1\nJNZ 2\nPRINT\nBIN\nHALT";
} // namespace
