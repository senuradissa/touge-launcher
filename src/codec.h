#ifndef CODEC_H
#define CODEC_H

/* Loads one of the PSP's PSP_MODULE_AV_ modules, unless it already is. Returns 0
 * if it can be used. */
int codec_load(int module);

#endif
