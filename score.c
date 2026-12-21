#include "beeper.h"

/* poll() uses the earlier of the current note end and the next UI event.
 * Expired steps are skipped, never replayed after a slow render. */
int beeper_next(Beeper *b, const Theme *theme, uint64_t now) {
  if (b->handoff && now >= b->handoff && b->pending == CUE_COUNT) b->pending = HANDOFF;
  if (b->pending != CUE_COUNT) {
    b->cue = &theme->cues[b->pending];
    b->handoff = b->pending == ACCEPTED ? now + 150 : 0;
    b->index = 0;
    b->deadline = now;
    b->pending = CUE_COUNT;
  }
  if (!b->cue || now < b->deadline) return -1;
  unsigned hz = 0;
  while (b->index < b->cue->count) {
    Note n = b->cue->notes[b->index++];
    b->deadline += n.ms;
    if (now < b->deadline) {
      hz = n.hz;
      break;
    }
  }
  if (now >= b->deadline) {
    b->cue = NULL;
    b->deadline = b->handoff;
  }
  return (int)hz;
}
