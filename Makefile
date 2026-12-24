CC ?= gcc
CXX ?= g++
PKG_CONFIG ?= pkg-config
PREFIX ?= /usr
LIBDIR ?= $(PREFIX)/lib/omarchy-splash

DEPS := aquamarine hyprutils pixman-1 libdrm freetype2 libinput xkbcommon
CFLAGS ?= -O2 -Wall -Wextra -std=gnu11
CXXFLAGS ?= -O2 -Wall -Wextra
override CFLAGS += -D_GNU_SOURCE $(shell $(PKG_CONFIG) --cflags freetype2 libpng)
# the standard aquamarine's headers need, even when a packager sets CXXFLAGS
override CXXFLAGS += -std=c++23 -D_GNU_SOURCE $(shell $(PKG_CONFIG) --cflags $(DEPS))
LDLIBS := $(shell $(PKG_CONFIG) --libs $(DEPS) libpng) -lm

OBJS := main.o display.o input.o render.o style.o
HDRS := splash.h display.hpp input.hpp
TARGET := omarchy-splashd

.PHONY: all clean install

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $(OBJS) $(LDLIBS)

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c -o $@ $<

%.o: %.cpp $(HDRS)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -c -o $@ $<

install: $(TARGET)
	install -Dm755 $(TARGET) "$(DESTDIR)$(LIBDIR)/$(TARGET)"

clean:
	rm -f $(TARGET) $(OBJS)
