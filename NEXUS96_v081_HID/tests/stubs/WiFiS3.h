#pragma once
#include <cstdint>
#include <cstddef>
#include <string>
#include <cstring>
#include <algorithm>
using std::size_t;
#define WL_NO_MODULE 255
#define WL_AP_LISTENING 7
#define WL_AP_CONNECTED 8
#define LED_BUILTIN 13
#define OUTPUT 1
#define INPUT_PULLUP 2
#define HIGH 1
#define LOW 0
static unsigned long clock_ms=0;
inline unsigned long millis(){return clock_ms;}
inline void delay(unsigned long n){clock_ms+=n;}
inline void pinMode(int,int){}
inline void digitalWrite(int,int){}
static int mockPin2=HIGH;
inline int digitalRead(int pin){return pin==2?mockPin2:HIGH;}
struct IPAddress{uint8_t a[4]={192,168,4,1}; uint8_t operator[](int i){return a[i];}};
struct SerialType{void begin(int){};int available(){return 0;}int read(){return -1;}template<class T> void print(T){}template<class T> void println(T){} } Serial;
struct WiFiClient{std::string input,output;size_t pos=0;bool open=true;size_t writeLimit=89;WiFiClient(){} explicit WiFiClient(std::string s):input(s){} int available(){return int(input.size()-pos);} int read(){return available()?(unsigned char)input[pos++]:-1;}bool connected(){return open;}explicit operator bool(){return open&&available();}size_t write(const uint8_t* b,size_t n){n=std::min(n,writeLimit);output.append((const char*)b,n);return n;}void stop(){open=false;}void setConnectionTimeout(int){}};
struct WiFiServer{WiFiServer(int){};void begin(){};void end(){};explicit operator bool(){return true;}WiFiClient available(){return WiFiClient();}};
struct WifiType{int current=WL_AP_LISTENING;bool failSTA=false;int status(){return current;}int begin(const char*,const char*){current=failSTA?0:3;return current;}void disconnect(){current=WL_AP_LISTENING;}void end(){current=0;}void setTimeout(unsigned long){}int scanNetworks(){return 2;}const char* SSID(uint8_t i){return i?"Other":"Lab";}int RSSI(uint8_t){return -40;}uint8_t encryptionType(uint8_t){return 4;}uint8_t channel(uint8_t){return 6;}int beginAP(const char*,const char*){current=WL_AP_LISTENING;return current;}IPAddress localIP(){return IPAddress();}} WiFi;
#define WL_CONNECTED 3
