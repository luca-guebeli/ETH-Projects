#ifndef KWS_MAX7219_H
#define KWS_MAX7219_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

int KWS_Max7219_Init(void);
uint32_t KWS_Max7219_ShowWord(const char *word);
uint32_t KWS_Max7219_LastUpdateMs(void);

#ifdef __cplusplus
}
#endif

#endif
