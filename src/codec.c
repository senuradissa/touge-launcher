#include <psputility.h>

#include "codec.h"

#define ALREADY_LOADED 0x80111102

int codec_load(int module) {
    int error = sceUtilityLoadModule(module);
    return error >= 0 || (unsigned)error == ALREADY_LOADED ? 0 : error;
}
