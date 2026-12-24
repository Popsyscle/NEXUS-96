#pragma once
#include <cstdint>
#include <cstring>
struct EEPROMType{uint8_t bytes[8192]; EEPROMType(){memset(bytes,255,sizeof(bytes));}int length(){return sizeof(bytes);}uint8_t read(int i){return bytes[i];}void update(int i,uint8_t v){bytes[i]=v;}} EEPROM;
