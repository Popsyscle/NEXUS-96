#pragma once
#include "Core.h"
namespace nxfs {
constexpr unsigned BASE=2048, COUNT=12, SIZE=512, PATH=64, DATA=432;
struct Entry { uint8_t kind=0; char path[PATH]={}; char data[DATA+1]={}; };
static const char* const dirs[]={"/","/bin","/etc","/home","/usr","/usr/apps","/usr/scripts","/var","/var/logs","/tmp","/dev","/mnt"};
inline bool fixed(const char* p){for(auto d:dirs)if(!strcmp(p,d))return true;return false;}
inline bool validPath(const char* p){if(*p!='/'||strlen(p)>=PATH)return false;for(;*p;p++)if(!(isalnum((unsigned char)*p)||strchr("/._-",*p)))return false;return true;}
inline bool normalize(const char* cwd,const char* in,char* out){char tmp[2*PATH+2];if(!*in)return false;int n=snprintf(tmp,sizeof(tmp),"%s%s%s",*in=='/'?"":cwd,*in=='/'?"":"/",in);if(n<0||n>=(int)sizeof(tmp))return false;strcpy(out,"/");char* p=tmp;while(*p){while(*p=='/')p++;if(!*p)break;char* q=p;while(*q&&*q!='/')q++;char c=*q;*q=0;if(!strcmp(p,"..")){char* slash=strrchr(out,'/');if(slash==out)out[1]=0;else *slash=0;}else if(strcmp(p,".")){size_t len=strlen(out),s=strlen(p);if(len+s+(len>1)>=PATH)return false;if(len>1)strcat(out,"/");strcat(out,p);}*q=c;p=q;}return validPath(out);}
inline void parent(const char* p,char* out){strcpy(out,p);char* q=strrchr(out,'/');if(q==out)out[1]=0;else *q=0;}
inline bool child(const char* dir,const char* p){size_t n=strlen(dir);if(!strcmp(dir,p))return false;return !strcmp(dir,"/")?p[0]=='/':!strncmp(dir,p,n)&&p[n]=='/';}
inline bool immediate(const char* dir,const char* p){if(!child(dir,p))return false;return !strchr(p+strlen(dir)+ (strcmp(dir,"/")!=0),'/');}
inline const char* name(const char* p){return strrchr(p,'/')+1;}
template<class E> bool ready(E& e){return e.length()>=BASE+COUNT*SIZE;}
template<class E> bool read(E& e,unsigned i,Entry& r){r=Entry();if(!ready(e)||i>=COUNT)return false;unsigned a=BASE+i*SIZE;if(e.read(a)!=0xA7)return false;uint8_t raw[SIZE-1];for(unsigned j=0;j<sizeof(raw);j++)raw[j]=e.read(a+1+j);unsigned n=raw[1]|(raw[2]<<8);uint16_t crc=raw[509]|(raw[510]<<8);if((raw[0]!=1&&raw[0]!=2)||n>DATA||nx::checksum(raw,509)!=crc||!memchr(raw+3,0,PATH))return false;r.kind=raw[0];memcpy(r.path,raw+3,PATH);memcpy(r.data,raw+3+PATH,n);r.data[n]=0;return validPath(r.path)&&strlen(r.data)==n&&(! (r.kind==2)||!n);}
template<class E> int find(E& e,const char* p,Entry& r){for(unsigned i=0;i<COUNT;i++)if(read(e,i,r)&&!strcmp(r.path,p))return i;r=Entry();return -1;}
template<class E> bool dir(E& e,const char* p){if(fixed(p))return true;Entry r;return find(e,p,r)>=0&&r.kind==2;}
template<class E> bool put(E& e,const char* p,uint8_t kind,const char* data){if(!ready(e)||!validPath(p)||fixed(p)||strlen(data)>DATA||(kind!=1&&kind!=2)||(kind==2&&*data))return false;char par[PATH];parent(p,par);if(!dir(e,par))return false;Entry r;int i=find(e,p,r);if(i>=0){if(r.kind!=kind)return false;if(!strcmp(r.data,data))return true;}else{for(unsigned j=0;j<COUNT;j++){if(!read(e,j,r)){i=j;break;}}}if(i<0)return false;uint8_t raw[SIZE-1]={};unsigned n=strlen(data);raw[0]=kind;raw[1]=n;raw[2]=n>>8;strcpy((char*)raw+3,p);memcpy(raw+3+PATH,data,n);uint16_t crc=nx::checksum(raw,509);raw[509]=crc;raw[510]=crc>>8;unsigned a=BASE+i*SIZE;e.update(a,0);for(unsigned j=0;j<sizeof(raw);j++)e.update(a+1+j,raw[j]);e.update(a,0xA7);return read(e,i,r)&&r.kind==kind&&!strcmp(r.path,p)&&!strcmp(r.data,data);}
template<class E> bool remove(E& e,const char* p){Entry r;int i=find(e,p,r);if(i<0)return false;Entry t;if(r.kind==2)for(unsigned j=0;j<COUNT;j++)if(read(e,j,t)&&child(p,t.path))return false;e.update(BASE+i*SIZE,0);return e.read(BASE+i*SIZE)==0;}
template<class E> void ls(E& e,const char* p,nx::Output& o,bool tree=false){for(auto d:dirs)if(tree?child(p,d):immediate(p,d)){o.add(tree?d:name(d));o.line("/");}Entry r;for(unsigned i=0;i<COUNT;i++)if(read(e,i,r)&&(tree?child(p,r.path):immediate(p,r.path))){o.add(tree?r.path:name(r.path));o.line(r.kind==2?"/":"");}}
}
