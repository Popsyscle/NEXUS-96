#pragma once
#include <string>
#include <cstdint>
struct MockKeyboard {
 std::string typed;
 bool started=false, fail=false;
 unsigned released=0;
 void begin(){started=true;}
 size_t write(uint8_t c){if(fail)return 0;typed+=(char)c;return 1;}
 void releaseAll(){released++;}
} Keyboard;
