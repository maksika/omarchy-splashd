#include "splash.h"

/* Sample the clock, never play catch-up frames. Time inside the intro is
 * in art direction milliseconds. Credential entry and idle use real time. */
uint64_t scene_update(SplashState *ui, CueId *cue) {
  uint64_t now = ui->now_ms;
  uint64_t intro = (now-ui->started)*ui->theme.speed/100;
  uint64_t idle = now-ui->activity, elapsed = now-ui->changed;
  Scene old = ui->scene, f = {0};
  unsigned delay = 25;
  *cue = CUE_COUNT;
  SceneKind kind = ui->theme.kind;
  if (ui->phase == PHASE_PROGRESS) {
    if (ui->unlocking) {
      f.stage = WAIT;
      f.ms = kind == TERMINAL ? elapsed % 700 : elapsed > 60000 ? 60000 : elapsed;
      if (kind == LOGIC) {
        if (elapsed >= 910) delay = idle < 60000 ? 60000-idle : 0;
        else delay = 65;
      }
      if (idle >= 60000) f.sleep = true;
    } else if (ui->changed && elapsed < (kind == CIPHER ? 6000 : 350)) {
      f.stage = WIPE;
      f.ms = elapsed;
      if (kind == WARROOM) delay = 350-elapsed;
      if (kind == CIPHER) {
        delay = elapsed < 5000 ? 50-elapsed%50 : 6000-elapsed;
        f.ms -= f.ms%50;
      }
    } else {
      f.stage = COVER;
      delay = 0;
    }
  } else if (kind == LOGIC) {
    f.blink = idle % 1000 < 500;
    f.stage = ui->password_failed ? FLASH : !ui->typed && intro < 1400 ? WAKE : ASK;
    f.ms = f.stage == FLASH ? 0 : intro%192000;
    delay = f.stage == FLASH ? 500-idle%500 : 75;
    f.sleep = idle >= 60000;
  } else if (kind == CIPHER) {
    f.blink = idle % 1000 < 500;
    if (ui->password_failed) {
      f.stage = FLASH;
      f.ms = elapsed < 1000 ? elapsed : 1000;
      delay = elapsed < 1000 ? 35 : 500-idle%500;
    } else if (!ui->typed && intro < 5084) {
      f.stage = WAKE;
      f.ms = intro;
      delay = intro < 3084 ? 25 : 35;
      if (intro < 3084 && old.ms/550 != f.ms/550) *cue = CHATTER;
    } else {
      f.stage = ASK;
      f.ms = ((now-ui->started)%85000)/50*50;
      delay = 50;
    }
    f.sleep = idle >= 60000;
  } else if (kind == WARROOM) {
    f.blink = idle % 1000 < 500;
    if (ui->password_failed) {
      f.stage = FLASH;
      delay = 500-idle%500;
    } else if (!ui->typed && intro < 4700) {
      f.stage = WAKE;
      f.ms = intro;
      if (old.ms < 2050 && intro >= 2050) *cue = STREAK;
    } else {
      f.stage = ASK;
      unsigned cycle = (intro >= 4700 ? intro-4700 : intro) % 8400;
      f.ms = cycle;
      delay = 500-idle%500;
      if (cycle < 6000) {
        unsigned move = (cycle < 3840 ? 480-cycle%480 : 6000-cycle)*100/ui->theme.speed+1;
        f.ms = cycle < 3840 ? cycle/480*480 : 3840;
        if (move < delay) delay = move;
      } else delay = 25;
    }
    f.sleep = idle >= 60000;
  } else {
    f.blink = idle % 1000 < 500;
    if (ui->password_failed && elapsed < 225) {
      f.stage = FLASH;
      f.ms = elapsed;
    } else if (!ui->typed && intro < 6550) {
      if (intro < 1900) {
        f.stage = WAKE;
        f.ms = intro;
      } else if (intro < 2750) {
        f.stage = PURGE;
        f.ms = intro-1900;
      } else if (intro < 4050) {
        f.stage = MATRIX;
        f.ms = intro-2750;
        if (old.stage == MATRIX && old.ms/360 != f.ms/360) *cue = CHATTER;
      } else if (intro < 5100) {
        f.stage = HOLD;
        unsigned left = (5100-intro)*100/ui->theme.speed + 1;
        delay = 500-idle%500;
        if (delay > left) delay = left;
      } else if (intro < 5650) {
        f.stage = ERASE;
        f.ms = intro-5100;
      } else {
        f.stage = PRINT;
        f.ms = intro-5650;
      }
    } else {
      f.stage = ASK;
      unsigned cycle = idle%8000;
      if (cycle >= 7400 && idle < 60000) f.ms = cycle-7400+1;
      else delay = 500-idle%500;
      if (cycle < 7400 && delay > 7400-cycle) delay = 7400-cycle;
      if (idle >= 60000) f.sleep = true;
    }
  }
  if ((old.stage != f.stage && (f.stage == PURGE || f.stage == MATRIX ||
       f.stage == ERASE || f.stage == WAIT)) ||
      (kind == TERMINAL && f.stage == ASK && f.ms && !old.ms) ||
      (f.stage == WAIT && old.stage == WAIT && f.ms < old.ms && idle < 2800))
    *cue = STREAK;
  if (f.sleep) {
    f.blink = true;
    f.ms = 0;
    delay = 0;
    *cue = CUE_COUNT;
  }
  ui->scene = f;
  return delay ? now + delay : 0;
}
