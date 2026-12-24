#pragma once
#include "Network.h"
// Single-user shell: working directory is shared by serial and web clients.
static char cwd[nxfs::PATH]="/home";
static bool station=false;
static char repoIndex[nxfs::DATA+1]="";
static char repoUrl[256]=NX_REPO;
inline bool repoLoad(){nxfs::Entry e;char h[96],path[256];if(nxfs::find(EEPROM,"/etc/repo.conf",e)>=0){if(e.kind!=1||strlen(e.data)>=sizeof(repoUrl)||!nxnet::url(e.data,h,path)){repoUrl[0]=0;return false;}strcpy(repoUrl,e.data);}else{strncpy(repoUrl,NX_REPO,sizeof(repoUrl)-1);repoUrl[sizeof(repoUrl)-1]=0;}return *repoUrl;}

struct Package {const char* name;const char* code;};
static const Package packages[]={{"counter",nx::DEMO},{"hello","SET 42\nPRINT\nHALT"},{"square","SET 12\nMUL 12\nPRINT\nHALT"},{"binary","SET 170\nBIN\nHALT"},{"adder","INPUT x\nINPUT y\nGET x\nADD y\nPRINT\nHALT"},{"compare","INPUT x\nCMP 10\nJLT 6\nTEXT 10 or more\nHALT\nTEXT Less than 10\nHALT"}};
inline bool pkgName(const char* n){size_t k=strlen(n);return k&&k<=24&&strspn(n,"abcdefghijklmnopqrstuvwxyz0123456789-_")==k;}
inline bool remoteHas(const char* name){char b[sizeof(repoIndex)];strcpy(b,repoIndex);for(char* p=b;*p;){char* q=strchr(p,'\n');if(q)*q=0;if(!strcmp(nx::trim(p),name))return true;if(!q)break;p=q+1;}return false;}
inline int fsError(nx::Output& o,const char* s,int code=400){o.line(s);return code;}
// Returns -1 for commands handled by the legacy shell.
inline int fileShell(char* cmd,const char* body,nx::Output& o){using namespace nxfs;
 char p[PATH],q[PATH],arg[600];Entry e;long legacy;const char* space=strchr(cmd,' ');const char* a=space?space+1:"";size_t verb=space?(size_t)(space-cmd):strlen(cmd);
 #define IS(s) (verb==strlen(s)&&!strncmp(cmd,s,verb))
 if(!dir(EEPROM,cwd))strcpy(cwd,"/home");
 if(IS("pwd")){o.line(cwd);return 200;}
 if(IS("df")){unsigned used=0;for(unsigned i=0;i<COUNT;i++)if(read(EEPROM,i,e))used++;o.add("Records: ");o.number(used);o.add(" / ");o.number(COUNT);o.line(" (files and custom dirs)");o.line("432 text bytes per file; 2048 bytes retained for legacy slots");return 200;}
 if(IS("neofetch")){o.line("N N  NEXUS-96 0.7 / NETWORK EDITION\nNNN  RA4M1 / Cortex-M4 48 MHz\nN N  SRAM 32 KiB / EEPROM 8 KiB\n     NXSH / 12x8 matrix");o.add("Network: ");o.line(station?"STA":"AP / offline");return 200;}
 if(IS("net")){o.line(station?"STA: router mode (Internet depends on router)":"AP: local only. Use net set SSID, then net test.");return 200;}
 if(IS("ls")||IS("tree")||IS("cd")){if(!normalize(cwd,*a?a:IS("cd")?"/home":cwd,p)||!dir(EEPROM,p))return fsError(o,"ERROR directory not found",404);if(IS("cd")){strcpy(cwd,p);o.line(cwd);}else ls(EEPROM,p,o,IS("tree"));return 200;}
 if(IS("mkdir")||IS("touch")||IS("rmdir")||IS("rm")||IS("cat")||IS("save")||IS("write")||IS("run")){
  if((IS("cat")||IS("rm")||IS("run"))&&nx::number(a,0,3,legacy))return -1;
  if((IS("save")||IS("write"))&&isdigit((unsigned char)*a)&&(a[1]==0||a[1]==' '))return -1;
  if(IS("run")&&(!*a||!strcmp(a,"demo")||!strcmp(a,"HALT")||!strcmp(a,"NOP")||!strcmp(a,"PRINT")||!strcmp(a,"BIN")||!strcmp(a,"INPUT")||!strcmp(a,"NEG")||!strcmp(a,"TEXT")||strchr(a,' ')||strchr(a,';')))return -1;
  if(strlen(a)>=sizeof(arg))return fsError(o,"ERROR argument length");strcpy(arg,a);char* data=nullptr;
  if(IS("write")||IS("save")){data=strchr(arg,' ');if(data)*data++=0;if(data&&body)return fsError(o,"ERROR choose inline text or body");if(body)data=(char*)body;if(!data)return fsError(o,"ERROR missing text");}
  if(!normalize(cwd,arg,p))return fsError(o,"ERROR invalid path (max 63 ASCII path chars, no spaces)");
  int ix=find(EEPROM,p,e);
  if(IS("cat")||IS("run")){if(ix<0||e.kind!=1)return fsError(o,"ERROR file not found",404);if(IS("cat"))o.add(e.data);else{for(char* t=e.data;*t;t++)if(*t==';')*t='\n';nx::run(e.data,o);}return 200;}
  if(IS("rm")||IS("rmdir")){if(ix<0||(IS("rm")&&e.kind!=1)||(IS("rmdir")&&e.kind!=2)||!strcmp(p,cwd)||child(p,cwd)||!remove(EEPROM,p))return fsError(o,"ERROR missing, wrong type, protected or directory not empty");o.line("REMOVED");return 200;}
  if(IS("mkdir")||IS("touch")){if(IS("mkdir")&&dir(EEPROM,p))return fsError(o,"ERROR directory exists");if(IS("touch")&&ix>=0&&e.kind==1)return 200;if(!put(EEPROM,p,IS("mkdir")?2:1,""))return fsError(o,"ERROR invalid parent, type or storage full");o.line("OK");return 200;}
  if(!put(EEPROM,p,1,data))return fsError(o,"ERROR write failed (max 432 bytes, parent must exist, check df)");o.line("SAVED AND VERIFIED");return 200;
 }
 if(IS("cp")||IS("mv")){char src[64],dst[64],extra[2];if(sscanf(a,"%63s %63s %1s",src,dst,extra)!=2||!normalize(cwd,src,p)||!normalize(cwd,dst,q)||find(EEPROM,p,e)<0||e.kind!=1)return fsError(o,"ERROR use cp/mv source destination (files only)");if(!strcmp(p,q))return 200;Entry t;if(fixed(q)||find(EEPROM,q,t)>=0)return fsError(o,"ERROR destination exists");if(!put(EEPROM,q,1,e.data))return fsError(o,"ERROR copy failed; check free records");if(IS("mv")&&!remove(EEPROM,p))return fsError(o,"ERROR copied but original retained",500);o.line("OK");return 200;}
 if(IS("curl")||IS("wget")){if(!station||WiFi.status()!=WL_CONNECTED)return fsError(o,"ERROR Internet needs STA mode");char url[350],dst[64],extra[2];int n=sscanf(a,"%349s %63s %1s",url,dst,extra);if((IS("curl")&&n!=1)||(IS("wget")&&n!=2))return fsError(o,"Usage: curl HTTPS_URL | wget HTTPS_URL path");if(IS("wget")&&!normalize(cwd,dst,p))return fsError(o,"ERROR invalid destination");char data[DATA+1];const char* err=nxnet::get(url,data,sizeof(data));if(err)return fsError(o,err);if(IS("curl"))o.add(data);else{if(!put(EEPROM,p,1,data))return fsError(o,"ERROR storage full or invalid destination");o.line("DOWNLOADED (not executed)");}return 200;}
 if(IS("nxpkg")){if(!strcmp(a,"update")){if(!*repoUrl){o.line("Built-in catalog ready. Use repo set OWNER/REPO.");return 200;}if(!station||WiFi.status()!=WL_CONNECTED)return fsError(o,"ERROR Internet needs STA mode");char u[350],b[DATA+1];int n=snprintf(u,sizeof(u),"%s/index.txt",repoUrl);if(n<0||n>=(int)sizeof(u))return fsError(o,"ERROR repo URL too long");const char* err=nxnet::get(u,b,sizeof(b));if(err)return fsError(o,err);strcpy(repoIndex,b);o.line("Remote catalog cached in RAM (not executed)");return 200;}
 if(!strcmp(a,"list")){ls(EEPROM,"/usr/apps",o);return 200;}
 if(!strcmp(a,"search")||!strncmp(a,"search ",7)){const char* filter=a[6]?a+7:"";for(auto& x:packages)if(strstr(x.name,filter)){o.add(x.name);o.line(" (built-in)");}char b[sizeof(repoIndex)];strcpy(b,repoIndex);for(char* t=b;*t;){char* end=strchr(t,'\n');if(end)*end=0;char* s=nx::trim(t);if(pkgName(s)&&strstr(s,filter)){o.add(s);o.line(" (remote)");}if(!end)break;t=end+1;}return 200;}
 bool install=!strncmp(a,"install ",8),removePkg=!strncmp(a,"remove ",7);if(!install&&!removePkg)return fsError(o,"Usage: nxpkg update|search [name]|list|install name|remove name");const char* name=a+(install?8:7);if(!pkgName(name))return fsError(o,"ERROR invalid package name");snprintf(p,sizeof(p),"/usr/apps/%s.nx",name);if(removePkg){if(find(EEPROM,p,e)<0||e.kind!=1||!remove(EEPROM,p))return fsError(o,"ERROR package not installed");o.line("REMOVED");return 200;}
 const char* source=nullptr;for(auto& x:packages)if(!strcmp(x.name,name))source=x.code;char data[DATA+1];if(!source){if(!*repoUrl||!remoteHas(name))return fsError(o,"ERROR package not found; nxpkg update");if(!station||WiFi.status()!=WL_CONNECTED)return fsError(o,"ERROR Internet needs STA mode");char u[350];int n=snprintf(u,sizeof(u),"%s/%s.nx",repoUrl,name);if(n<0||n>=(int)sizeof(u))return fsError(o,"ERROR repo URL too long");const char* err=nxnet::get(u,data,sizeof(data));if(err)return fsError(o,err);source=data;}if(!put(EEPROM,p,1,source))return fsError(o,"ERROR storage full or write failure");o.add("INSTALLED (not executed): ");o.line(p);return 200;}
 #undef IS
 return -1;
}
