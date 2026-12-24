#pragma once
#include "WiFiS3.h"
static std::string sslResponse;
struct WiFiSSLClient:WiFiClient{int connect(const char*,uint16_t){input=sslResponse;return 1;}};
