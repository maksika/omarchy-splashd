CC ?= gcc
HOSTCC ?= cc
PKG_CONFIG ?= pkg-config
PREFIX ?= /usr
LIBDIR ?= $(PREFIX)/lib/omarchy-splash

DEPS := libdrm freetype2 libinput xkbcommon libudev
CFLAGS ?= -O2 -Wall -Wextra -std=gnu11
override CFLAGS += -D_GNU_SOURCE
LDLIBS = $(shell $(PKG_CONFIG) --libs $(DEPS)) -lm

SRCS := main.c beeper.c score.c theme.c timeline.c render.c drm.c input.c
HDRS := beeper.h splash.h scene.inc mother.inc vector.inc warroom.inc coast.inc cipher.inc logic.inc type.inc baked.inc
TARGET := omarchy-splashd

.PHONY: all clean install

all: $(TARGET)

$(TARGET) test-runner: override CFLAGS += $(shell $(PKG_CONFIG) --cflags $(DEPS))

$(TARGET): $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ $(SRCS) $(LDFLAGS) $(LDLIBS)

bake: bake.c type.inc
	$(HOSTCC) -O2 -Wall -Wextra -o $@ bake.c -lm

baked.inc: bake
	./bake > $@.tmp
	mv $@.tmp $@

latency: latency.c theme.c timeline.c render.c $(HDRS)
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ latency.c theme.c timeline.c render.c $(LDFLAGS) $(shell $(PKG_CONFIG) --cflags --libs freetype2) -lm

install: $(TARGET)
	install -Dm755 $(TARGET) "$(DESTDIR)$(LIBDIR)/$(TARGET)"
	install -Dm644 -t "$(DESTDIR)$(LIBDIR)/themes" themes/*.theme

clean:
	rm -f $(TARGET) preview test-runner latency bake baked.inc baked.inc.tmp

preview: preview.c score.c theme.c timeline.c render.c $(HDRS)
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ preview.c score.c theme.c timeline.c render.c $(LDFLAGS) $(shell $(PKG_CONFIG) --cflags --libs freetype2 libpng) -lm

.PHONY: check
check: test-runner
	./test-runner

test-runner: test.c $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ test.c score.c theme.c timeline.c render.c drm.c input.c $(LDFLAGS) $(LDLIBS)
