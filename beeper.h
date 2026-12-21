#ifndef OMARCHY_BEEPER_H
#define OMARCHY_BEEPER_H

#include "splash.h"

typedef struct {
  int fd;
  bool enabled;
  CueId pending;
  const Cue *cue;
  unsigned index;
  uint64_t deadline, handoff;
} Beeper;

void beeper_start(Beeper *b);
void beeper_probe(Beeper *b);
void beeper_stop_cue(Beeper *b);
void beeper_stop(Beeper *b);
void beeper_silence(void);
int beeper_next(Beeper *b, const Theme *theme, uint64_t now);
void beeper_tick(Beeper *b, const Theme *theme, uint64_t now);

#endif
