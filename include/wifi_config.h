#pragma once

#if __has_include("wifi_config.local.h")
#include "wifi_config.local.h"
#else
#define WIFI_CELULAR ""
#define SENHA_CELULAR ""
#define CHAVE_API ""
#endif
