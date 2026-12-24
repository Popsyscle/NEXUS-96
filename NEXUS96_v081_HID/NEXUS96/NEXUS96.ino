// NEXUS-96: Arduino UNO R4 WiFi, official board libraries only.
#include <WiFiS3.h>
#include <Arduino_LED_Matrix.h>
#include <EEPROM.h>
#include "Config.h"
#include "Core.h"
#include "WebUI.h"
#include "ShellLang.h"
#include "NetStore.h"
#include "HIDLab.h"

ArduinoLEDMatrix matrix;
WiFiServer server(80);
bool apReady=false, builtinOn=false;
uint8_t pixels[8][12]={};
char scanCache[2048]="Scan not run.\n";
char inputBody[600];
char serialLine[600];size_t serialN=0;bool serialOverflow=false;
nx::Output reply;
const char* LOGO[8]={"000000000000","010000000010","011000000110","010100001010","010010010010","010001100010","010000000010","000000000000"};
const char* CHECK[8]={"000000000000","000000000010","000000000100","000000001000","001000010000","000100100000","000011000000","000000000000"};
const char* CROSS[8]={"000000000000","001000000100","000100001000","000010010000","000001100000","000010010000","000100001000","001000000100"};

void refreshMatrix(){matrix.renderBitmap(pixels,8,12);}
void showIcon(const char* const rows[]){for(int y=0;y<8;y++)for(int x=0;x<12;x++)pixels[y][x]=rows[y][x]=='1';refreshMatrix();}
void matrixOff(){memset(pixels,0,sizeof(pixels));refreshMatrix();}
void bootAnimation(){showIcon(LOGO);delay(450);for(int x=0;x<12;x++){pixels[7][x]=1;refreshMatrix();delay(35);}showIcon(CHECK);}
void scanAtBoot(){nx::Output out;int n=WiFi.scanNetworks();if(n<0){out.line("Scan unavailable. Reboot to retry.");}else{out.add("Networks found: ");out.number(n);out.add("\nSSID | dBm | CH | ENC code\n");int limit=n>20?20:n;for(int i=0;i<limit;i++){const char* s=WiFi.SSID(i);char name[33];size_t j=0;if(s)for(;j<32&&s[j];j++){unsigned char c=(unsigned char)s[j];name[j]=(c>=32&&c<=126)?(char)c:'?';}name[j]=0;out.add(j?name:"(hidden)");out.add(" | ");out.number(WiFi.RSSI(i));out.add(" | ");out.number(WiFi.channel(i));out.add(" | ");out.number(WiFi.encryptionType(i));out.add("\n");}if(n>limit)out.line("First 20 shown.");}strncpy(scanCache,out.data,sizeof(scanCache)-1);scanCache[sizeof(scanCache)-1]=0;}
void addIP(nx::Output& o,IPAddress ip){for(int i=0;i<4;i++){if(i)o.add(".");o.number(ip[i]);}}
void systemInfo(nx::Output& o){o.line("NEXUS-96 v0.8.1 / RA4M1");o.line("ARM Cortex-M4 | 48 MHz");o.line("Physical SRAM: 32 KiB");o.line("Flash: 256 KiB");o.add("EEPROM bytes: ");o.number(EEPROM.length());o.add("\nVM: 16 cells, signed 16-bit\nStorage: legacy 4 x 480 + 12 filesystem records\nUptime (s): ");o.number(millis()/1000UL);o.add("\nNetwork: ");o.line(station?"STA":"AP");o.line(apReady?"READY":"OFFLINE");if(apReady){o.add("IP: ");addIP(o,WiFi.localIP());o.add("\n");}o.add("LED L: ");o.line(builtinOn?"ON":"OFF");}
int fail(nx::Output& o,const char* s,int code){o.clear();o.line(s);return code;}
// Returns HTTP status. Input modified only at first LF. All commands are local to board.
static char pendingSSID[33]={};
static char job[600]={};
static nx::Output jobResult;
static bool jobPending=false;
static unsigned long jobTime=0;
static bool apRetry=false;
static unsigned long retryAt=0;
int execute(char* request,nx::Output& o);
int netCommand(char* cmd,const char* body,nx::Output& o){
 if(!strcmp(cmd,"net status")||!strcmp(cmd,"net")){nxcred::Record r;o.line(station?"STA / router":"AP / private terminal");o.add("Saved WiFi: ");o.line(nxcred::load(EEPROM,r)?r.ssid:"(none)");o.line(jobPending?"Job queued":"Use net result for last job");return 200;}
 if(!strcmp(cmd,"net result")){o.add(jobResult.data[0]?jobResult.data:"No job yet.\n");return 200;}
 if(!strncmp(cmd,"net set ",8)){const char* ssid=cmd+8;if(!nxcred::valid(ssid,"12345678"))return fail(o,"ERROR SSID 1..32 bytes",400);strcpy(pendingSSID,ssid);o.line("Enter router password in the masked prompt.");return 200;}
 if(!strcmp(cmd,"net password")){if(!*pendingSSID||!body)return fail(o,"ERROR use net set SSID in web terminal",400);bool ok=nxcred::save(EEPROM,pendingSSID,body);if(!ok)return fail(o,"ERROR password must be 8..63 printable ASCII characters",400);memset(pendingSSID,0,sizeof(pendingSSID));o.line("WiFi saved. Use net test or nxpkg install NAME.");return 200;}
 if(!strcmp(cmd,"net forget")){memset(pendingSSID,0,sizeof(pendingSSID));if(!nxcred::forget(EEPROM))return fail(o,"ERROR erase failed",400);o.line("Saved WiFi removed");return 200;}
 if(!strcmp(cmd,"repo")||!strcmp(cmd,"repo show")){o.line(*repoUrl?repoUrl:"No remote repo configured");return 200;}
 if(!strncmp(cmd,"repo set ",9)){const char* a=cmd+9;size_t n=strlen(a);const char* slash=strchr(a,'/');if(!slash||slash==a||!slash[1]||strchr(slash+1,'/')||n>100||strstr(a,"..")||strspn(a,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_/.")!=n)return fail(o,"Usage: repo set OWNER/REPO (public, branch main)",400);char url[256];snprintf(url,sizeof(url),"https://raw.githubusercontent.com/%s/main/packages",a);if(!nxfs::put(EEPROM,"/etc/repo.conf",1,url))return fail(o,"ERROR cannot save repo; check df",400);strcpy(repoUrl,url);repoIndex[0]=0;o.line(repoUrl);return 200;}
 if(!strcmp(cmd,"repo forget")){nxfs::Entry e;if(nxfs::find(EEPROM,"/etc/repo.conf",e)>=0&&!nxfs::remove(EEPROM,"/etc/repo.conf"))return fail(o,"ERROR remove repo",400);repoUrl[0]=repoIndex[0]=0;o.line("Repo removed");return 200;}
 bool install=!strncmp(cmd,"nxpkg install ",14);bool remoteInstall=install; if(install){if(!pkgName(cmd+14))return fail(o,"ERROR package name",400);for(auto& x:packages)if(!strcmp(x.name,cmd+14))remoteInstall=false;}
 bool update=!strcmp(cmd,"nxpkg update")&&*repoUrl;
 bool test=!strcmp(cmd,"net test");bool download=!strncmp(cmd,"wget ",5)||!strncmp(cmd,"curl ",5);
 if(remoteInstall&&!*repoUrl)return fail(o,"ERROR package not found; repo set OWNER/REPO",400);
 if(!test&&!update&&!remoteInstall&&!download)return -1;
 if(body)return fail(o,"ERROR network job needs one command",400);
 if(station&&!test&&!remoteInstall)return -1;
 if(jobPending)return fail(o,"ERROR job already queued",400);
 nxcred::Record r;if(!station&&!nxcred::load(EEPROM,r))return fail(o,"ERROR use net set SSID first",400);
 if(strlen(cmd)>=sizeof(job))return fail(o,"ERROR command too long",400);
 strcpy(job,cmd);nxhid::cancel();jobPending=true;jobTime=millis();jobResult.clear();jobResult.line("QUEUED");o.line("QUEUED. AP will disappear temporarily. Reconnect to NEXUS-96, then net result.");return 200;
}
int execute(char* request,nx::Output& o){o.clear();char* body=strchr(request,'\n');if(body)*body++=0;char* cmd=nx::trim(request);
 int hidCode=nxhid::command(cmd,body,o,jobPending||station||!apReady);if(hidCode>=0)return hidCode;
 int netCode=netCommand(cmd,body,o);if(netCode>=0)return netCode;
 // Expansion is restricted to known shell argument positions, never program source.
 char expanded[600];const char* firstSpace=strchr(cmd,' ');if(firstSpace&&strchr(firstSpace+1,'$')){size_t verb=firstSpace-cmd;const char* verbs[]={"echo","calc","cd","ls","tree","mkdir","rmdir","touch","cat","rm","cp","mv","wc","head","tail","hex"};bool allowed=false;for(auto v:verbs)if(strlen(v)==verb&&!strncmp(cmd,v,verb))allowed=true;if(allowed){memcpy(expanded,cmd,verb+1);if(!nxsh::expand(firstSpace+1,expanded+verb+1,sizeof(expanded)-verb-1))return fail(o,"ERROR invalid or undefined variable / expansion too long",400);cmd=expanded;}}
 int lang=nxsh::command(cmd,body,o);if(lang>=0)return lang;
 int fs=fileShell(cmd,body,o);if(fs>=0)return fs;
 if(!strcmp(cmd,"help")){o.line("NEXUS SHELL 0.8.1 | commands");o.line("help, info, uname, uptime, free, pwd");o.line("wifi, ip, guide, echo <text>");o.line("slots, cat <0..3>, rm <0..3>");o.line("save <slot> <text>, load <slot>, erase <slot>");o.line("run demo, run <slot>, run <instructions separated by ;>");o.line("vmhelp, calc <a> <+|-|*|/> <b>");o.line("led on/off, matrix logo/check/off/show");o.line("matrix set <x 0..11> <y 0..7> <0|1>");o.line("draw <96 bits>");o.line("pwd, cd <dir>, ls [dir], tree [dir], mkdir, rmdir, touch");o.line("cat <file>, write <file> <text>, cp, mv, rm, df, run <file>");o.line("net, curl <https-url>, wget <https-url> <file>");o.line("nxpkg update/search/list/install/remove, neofetch");o.line("set NAME value, vars, printenv NAME, unset NAME, let NAME expression");o.line("read NAME, input value, cancel, status | echo $NAME, calc $NAME + 1");o.line("writevar FILE NAME, readvar FILE NAME, append FILE text");o.line("wc FILE, head FILE, tail FILE, grep WORD FILE, hex FILE");o.line("net set SSID, net test, net status, net result, net forget");o.line("repo set OWNER/REPO, repo show, repo forget");o.line("hid help/init/list/preview/arm/run/status/cancel (fixed text test)");o.line("Browser: clear, history, logout, nano <file>, edit <slot>");return 200;}
 if(!strcmp(cmd,"uname")){o.line("NEXUS-96 0.8.1 / RA4M1 / ARM Cortex-M4");return 200;}
 if(!strcmp(cmd,"pwd")){o.line("/memory");return 200;}
 if(!strcmp(cmd,"uptime")){o.number(millis()/1000UL);o.line(" seconds");return 200;}
 if(!strcmp(cmd,"ip")){if(!apReady)return fail(o,"Network offline",400);addIP(o,WiFi.localIP());o.add("\n");return 200;}
 if(!strcmp(cmd,"free")||!strcmp(cmd,"mem")){o.line("Physical SRAM: 32768 bytes (not free RAM)");o.line("Flash: 262144 bytes (total)");o.add("EEPROM: ");o.number(EEPROM.length());o.line(" bytes total");size_t used=0;char t[nx::MAX_SOURCE+1];for(unsigned i=0;i<nx::SLOT_COUNT;i++)if(nx::load(EEPROM,i,t))used+=strlen(t);o.add("User payload stored: ");o.number(used);o.line(" / 1920 bytes");o.line("Legacy 4 slots, max 480 bytes; use df for new filesystem");return 200;}
 if(!strcmp(cmd,"echo")){o.add("\n");return 200;}
 if(!strncmp(cmd,"echo ",5)){o.line(cmd+5);return 200;}
 if(!strcmp(cmd,"vmhelp")){o.line("SET n | ADD n | SUB n | MUL n | DIV n | MOD n");o.line("STORE 0..15 | LOAD 0..15 | PRINT | BIN | NOP | HALT");o.line("JMP line | JZ line | JNZ line (1-based)");o.line("16-bit signed integers; decimal, 0b or 0x literals");o.line("BIN prints 8 bits for 0..255. # comments.");o.line("run SET 7; ADD 5; PRINT; HALT");o.line("save 0 SET 7; ADD 5; PRINT; HALT  |  run 0");o.line("LET name value | GET name | PUT name | INPUT [name]");o.line("Operands: literal, name or $name; PRINT [operand] | TEXT message | NEG");o.line("CMP operand | JE/JNE/JLT/JGT/JLE/JGE line (1-based)");o.line("INPUT pauses: input <integer> resumes; cancel stops");o.line("16 named numeric variables + 16 cells; 480 bytes, 64 lines, 512 steps, 64 outputs");return 200;}
 if(!strcmp(cmd,"info")){systemInfo(o);return 200;}
 if(!strcmp(cmd,"wifi")){o.add(scanCache);return 200;}
 if(!strcmp(cmd,"guide")){o.line("SECURITY NOTES / defensive reference");o.line("FTP (21/TCP): classic FTP is unencrypted. Prefer SFTP/SSH or FTPS as appropriate; disable unused services.");o.line("WPS: disable PIN-based WPS if not needed; use WPA2/WPA3 and a strong unique passphrase.");o.line("IRC: identify exact server version; update supported releases and restrict network access.");o.line("CVE-2010-2075: historical compromised UnrealIRCd 3.2.8.1 distribution; use verified supported releases.");o.line("An open port alone does not establish a vulnerability.");o.line("Record only authorized lab observations in the editor.");return 200;}
 if(!strcmp(cmd,"slots")||!strcmp(cmd,"ls")){char t[nx::MAX_SOURCE+1];for(unsigned i=0;i<nx::SLOT_COUNT;i++){o.add("SLOT ");o.number(i);o.add(": ");if(nx::load(EEPROM,i,t)){o.number(strlen(t));o.line(" bytes");}else o.line("empty / invalid");}return 200;}
 if(!strcmp(cmd,"led on")||!strcmp(cmd,"led off")){builtinOn=!strcmp(cmd,"led on");digitalWrite(LED_BUILTIN,builtinOn?HIGH:LOW);o.line(builtinOn?"LED ON":"LED OFF");return 200;}
 if(!strcmp(cmd,"matrix logo")){showIcon(LOGO);o.line("OK LOGO");return 200;}
 if(!strcmp(cmd,"matrix check")){showIcon(CHECK);o.line("OK CHECK");return 200;}
 if(!strcmp(cmd,"matrix off")){matrixOff();o.line("OK MATRIX OFF");return 200;}
 if(!strcmp(cmd,"matrix show")){for(int y=0;y<8;y++){for(int x=0;x<12;x++)o.add(pixels[y][x]?"#":".");o.add("\n");}return 200;}
 if(!strncmp(cmd,"matrix set ",11)){char xstr[12],ystr[12],vstr[12],extra[2];long x,y,v;if(sscanf(cmd+11,"%11s %11s %11s %1s",xstr,ystr,vstr,extra)!=3||!nx::number(xstr,0,11,x)||!nx::number(ystr,0,7,y)||!nx::number(vstr,0,1,v))return fail(o,"ERROR matrix set x y 0|1 (x 0..11, y 0..7)",400);pixels[y][x]=(uint8_t)v;refreshMatrix();o.line("OK PIXEL");return 200;}
 if(!strncmp(cmd,"draw ",5)){const char* p=cmd+5;if(strlen(p)!=96||strspn(p,"01")!=96)return fail(o,"ERROR need 96 binary digits",400);for(int i=0;i<96;i++)pixels[i/12][i%12]=p[i]=='1';refreshMatrix();o.line("OK FRAME");return 200;}
 if(!strcmp(cmd,"run demo")){nx::run(nx::DEMO,o);return 200;}
 if(!strcmp(cmd,"run")||!strncmp(cmd,"run ",4)){
   char source[nx::MAX_SOURCE+1];const char* text=body;long slot;
   if(strcmp(cmd,"run")){if(body)return fail(o,"ERROR use one program source",400);if(nx::number(cmd+4,0,3,slot)){if(!nx::load(EEPROM,slot,source))return fail(o,"ERROR slot empty or corrupt",404);text=source;}else text=cmd+4;}
   if(!text||!*text)return fail(o,"ERROR missing program",400);
   if(strlen(text)>nx::MAX_SOURCE){o.line("ERROR source too long");return 200;}
   if(text!=source)strcpy(source,text);
   for(char* q=source;*q;q++)if(*q==';')*q='\n';
   nx::run(source,o);return 200;
 }
 if(!strncmp(cmd,"calc ",5)){char a[24],b[24],op[4],extra[2];long x,y;int fields=sscanf(cmd+5,"%23s %3s %23s %1s",a,op,b,extra);if(fields!=3||!nx::number(a,-32768,32767,x)||!nx::number(b,-32768,32767,y)||strlen(op)!=1||!strchr("+-*/%",op[0]))return fail(o,"ERROR use calc 7 + 5 (integer)",400);if((op[0]=='/'||op[0]=='%')&&!y)return fail(o,"ERROR division by zero",400);long result=op[0]=='+'?x+y:op[0]=='-'?x-y:op[0]=='*'?x*y:op[0]=='%'?x%y:x/y;o.number(result);o.add("\n");return 200;}
 bool isSave=!strncmp(cmd,"save ",5)||!strncmp(cmd,"write ",6),isLoad=!strncmp(cmd,"load ",5)||!strncmp(cmd,"cat ",4),isErase=!strncmp(cmd,"erase ",6)||!strncmp(cmd,"rm ",3);
 if(isSave||isLoad||isErase){char* arg=strchr(cmd,' ')+1;arg=nx::trim(arg);char* inlineText=nullptr;if(isSave){char* sep=arg;while(*sep&&!isspace((unsigned char)*sep))++sep;if(*sep){*sep++=0;inlineText=nx::trim(sep);}}long slot;if(!nx::number(arg,0,3,slot))return fail(o,"ERROR slot 0..3",400);
 if(isSave){if(body&&inlineText)return fail(o,"ERROR use one text source",400);const char* text=body?body:inlineText;if(!text||strlen(text)>nx::MAX_SOURCE)return fail(o,"ERROR missing text or more than 480 bytes",400);char old[nx::MAX_SOURCE+1];if(nx::load(EEPROM,slot,old)&&!strcmp(text,old)){o.line("ALREADY SAVED");return 200;}if(!nx::save(EEPROM,slot,text))return fail(o,"ERROR EEPROM save",500);char check[nx::MAX_SOURCE+1];if(!nx::load(EEPROM,slot,check)||strcmp(text,check))return fail(o,"ERROR EEPROM verification",500);o.line("SAVED AND VERIFIED");return 200;}
 if(isErase){if(!nx::erase(EEPROM,slot))return fail(o,"ERROR EEPROM erase",500);o.line("ERASED");return 200;}
 char t[nx::MAX_SOURCE+1];if(!nx::load(EEPROM,slot,t))return fail(o,"ERROR slot empty or corrupt",404);o.add(t);return 200;}

 return fail(o,"ERROR unknown command; use help",400);}

// Minimal bounded HTTP/1.1 handler. No remote shell, no CORS, no executable host actions.
int readByte(WiFiClient& c,unsigned long start){while(millis()-start<5000UL){if(c.available()){int v=c.read();if(v>=0)return v;}else if(!c.connected())return -1;delay(1);}return -1;}
bool readLine(WiFiClient& c,char* line,size_t cap,unsigned long start){size_t n=0;while(true){int v=readByte(c,start);if(v<0||v==0)return false;if(v=='\n'){line[n]=0;return true;}if(v=='\r')continue;if(n+1>=cap)return false;line[n++]=(char)v;}}
bool eqi(const char* a,const char* b){while(*a&&*b){if(tolower((unsigned char)*a++)!=tolower((unsigned char)*b++))return false;}return *a==*b;}
void sendResponse(WiFiClient& c,int code,const char* type,const char* data){const char* reason=code==200?"OK":code==400?"Bad Request":code==403?"Forbidden":code==404?"Not Found":code==405?"Method Not Allowed":code==413?"Content Too Large":code==431?"Request Header Fields Too Large":"Internal Server Error";char hdr[400];size_t len=strlen(data);int h=snprintf(hdr,sizeof(hdr),"HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %lu\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nContent-Security-Policy: default-src 'self'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'\r\n\r\n",code,reason,type,(unsigned long)len);if(h<=0||(size_t)h>=sizeof(hdr))return;const char* blocks[]={hdr,data};size_t lens[]={(size_t)h,len};for(int b=0;b<2;b++){size_t p=0;unsigned long start=millis();while(p<lens[b]&&millis()-start<6000UL){size_t chunk=lens[b]-p;if(chunk>512)chunk=512;size_t sent=c.write((const uint8_t*)blocks[b]+p,chunk);if(sent>chunk)return;if(!sent){if(!c.connected())return;delay(2);}else p+=sent;}}}
void sendText(WiFiClient& c,int code,const char* s){sendResponse(c,code,"text/plain; charset=utf-8",s);}
void serve(WiFiClient& c){unsigned long start=millis();char line[512],method[8],path[100],version[16],extra[2];if(!readLine(c,line,sizeof(line),start)||sscanf(line,"%7s %99s %15s %1s",method,path,version,extra)!=3){sendText(c,400,"Bad request\n");return;}
 long length=-1;bool authorized=false,hasKey=false,chunked=false,plain=false;unsigned count=0;size_t total=0;while(true){if(!readLine(c,line,sizeof(line),start)){sendText(c,431,"Header too long or timeout\n");return;}if(!line[0])break;total+=strlen(line);if(++count>40||total>4096){sendText(c,431,"Too many headers\n");return;}char* colon=strchr(line,':');if(!colon){sendText(c,400,"Bad header\n");return;}*colon++=0;char* val=nx::trim(colon);if(eqi(line,"Content-Length")){if(length!=-1||!nx::number(val,0,1000000,length)||strspn(val,"0123456789")!=strlen(val)){sendText(c,400,"Bad length\n");return;}}else if(eqi(line,"Transfer-Encoding"))chunked=true;else if(eqi(line,"X-Nexus-Key")){if(hasKey){sendText(c,400,"Duplicate key\n");return;}hasKey=true;authorized=!strcmp(val,NX_PANEL_KEY);}else if(eqi(line,"Content-Type"))plain=!strncmp(val,"text/plain",10)&&(val[10]==0||val[10]==';');}
 if(!strcmp(method,"GET")&&!strcmp(path,"/")){sendResponse(c,200,"text/html; charset=utf-8",NX_PAGE);return;}
 if(strcmp(path,"/api")){sendText(c,404,"Not found\n");return;}
 if(strcmp(method,"POST")){sendText(c,405,"POST only\n");return;}
 if(!authorized){sendText(c,403,"Clave del panel incorrecta\n");return;}
 if(chunked||length<0||!plain){sendText(c,400,"Use text/plain with Content-Length\n");return;}
 if(length>=(long)sizeof(inputBody)){sendText(c,413,"Request too large\n");return;}
 for(long i=0;i<length;i++){int v=readByte(c,start);if(v<=0){sendText(c,400,"Body incomplete or invalid\n");return;}inputBody[i]=(char)v;}inputBody[length]=0;int code=execute(inputBody,reply);memset(inputBody,0,sizeof(inputBody));sendText(c,code,reply.data);}
void serialPoll(){while(Serial.available()){int v=Serial.read();if(v<0)break;if(v=='\r')continue;if(v=='\n'){if(serialOverflow)Serial.println("ERROR line too long");else if(serialN){serialLine[serialN]=0;execute(serialLine,reply);Serial.println(reply.data);}serialN=0;serialOverflow=false;}else if(serialN+1<sizeof(serialLine)&&v>0&&!serialOverflow)serialLine[serialN++]=(char)v;else serialOverflow=true;}}
bool startAP(){station=false;int status=WiFi.beginAP(NX_SSID,NX_WIFI_PASS);if(status!=WL_AP_LISTENING&&status!=WL_AP_CONNECTED){apReady=false;showIcon(CROSS);return false;}delay(1000);server.begin();apReady=(bool)server;showIcon(apReady?LOGO:CROSS);return apReady;}
void runJob(){nxhid::cancel();jobPending=false;apReady=false;server.end();WiFi.disconnect();delay(2000);matrixOff();jobResult.clear();nxcred::Record r;bool connected=false;
 if(nxcred::load(EEPROM,r)){WiFi.setTimeout(15000);connected=WiFi.begin(r.ssid,r.pass)==WL_CONNECTED;}
#if NX_STA_MODE
 else if(*NX_STA_SSID){WiFi.setTimeout(15000);connected=WiFi.begin(NX_STA_SSID,NX_STA_PASS)==WL_CONNECTED;}
#endif
 memset(r.pass,0,sizeof(r.pass));station=connected;
 if(connected)delay(3000);
 if(!connected)jobResult.line("ERROR router connection failed. Check SSID/password and 2.4 GHz.");
 else if(!strcmp(job,"net test")){jobResult.line("OK router association (Internet not tested)");}
 else {int rc=200; if(!strncmp(job,"nxpkg install ",14)&&!remoteHas(job+14)){char update[]="nxpkg update";rc=fileShell(update,nullptr,jobResult);if(rc==200)jobResult.clear();}if(rc==200){rc=fileShell(job,nullptr,jobResult);if(rc<0)jobResult.line("ERROR unknown job");}}
 memset(job,0,sizeof(job));WiFi.disconnect();WiFi.end();delay(300);if(!startAP()){apRetry=true;retryAt=millis();jobResult.line("AP restore failed; retrying. Power cycle if necessary.");}else apRetry=false;
 Serial.println("Network job finished; use net result.");
}
void setup(){nxhid::setup();Serial.begin(115200);pinMode(LED_BUILTIN,OUTPUT);digitalWrite(LED_BUILTIN,LOW);matrix.begin();repoLoad();bootAnimation();Serial.println("NEXUS-96 BOOT / v0.8.1");if(WiFi.status()==WL_NO_MODULE){Serial.println("WiFi module not responding. Serial shell available.");showIcon(CROSS);return;}
#if NX_BOOT_SCAN
 scanAtBoot();
#endif
 
#if NX_STA_MODE
 int status;
 if(*NX_STA_SSID){WiFi.setTimeout(15000);status=WiFi.begin(NX_STA_SSID,NX_STA_PASS);if(status==WL_CONNECTED){station=true;delay(1000);server.begin();apReady=true;showIcon(LOGO);Serial.print("STA IP: http://");Serial.println(WiFi.localIP());return;}Serial.println("STA failed; falling back to AP");WiFi.disconnect();}
#endif
 if(!startAP()){Serial.println("AP start failed; retrying");apRetry=true;retryAt=millis();return;}Serial.print("SSID: ");Serial.println(NX_SSID);Serial.print("Open http://");Serial.println(WiFi.localIP());Serial.println("Terminal key: see Config.h. Serial shell: help.");}
void loop(){nxhid::tick();serialPoll();if(jobPending&&millis()-jobTime>=500){runJob();}if(apRetry&&millis()-retryAt>=5000){nxhid::cancel();WiFi.end();apRetry=!startAP();retryAt=millis();}if(apReady){WiFiClient client=server.available();if(client){serve(client);delay(5);client.stop();}}delay(2);}
