// What kind of signal is on the channel, by its sync words alone: no decoder, integer math. Feed the discriminator's
// sound at 24 000 samples a second; a mode is named once its sync word has been seen twice, a frame apart.
#ifndef MODEDET_H
#define MODEDET_H
#include <stdint.h>
enum { MD_NONE, MD_P25, MD_M17, MD_NXDN48, MD_NXDN96, MD_DPMR, MD_YSF, MD_DSTAR, MD_DMR, MD_COUNT };
unsigned MD_Size(void);
void     MD_Start(void *room);                       // MD_Size() bytes, word aligned
unsigned MD_Push(const int16_t *x, uint32_t n);      // back: the mode, once it is sure (MD_NONE till then)
#endif
