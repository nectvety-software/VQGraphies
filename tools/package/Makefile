# VQGraphies @VERSION@ - package makefile (gcc + ar; no configure step).
#
#   make            build build/libvqg.a from src/ + engine/
#   make demo       build and run examples/demo.c -> demo.ppm
#   make install    install headers, archive and pkg-config file (PREFIX=/usr/local)
#   make clean

CC       ?= gcc
AR       ?= ar
CFLAGS   ?= -std=c99 -O2
CPPFLAGS += -Iinclude
LDLIBS   += -lm
PREFIX   ?= /usr/local
DESTDIR  ?=

LIB_SRC := $(wildcard src/*.c)
ENG_SRC := engine/vqe.c engine/vqe_draw.c engine/vqe_font.c \
           engine/vqe_display.c engine/vqe_path.c
OBJ := $(patsubst %.c,build/obj/%.o,$(LIB_SRC) $(ENG_SRC))

all: build/libvqg.a

build/obj/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

build/libvqg.a: $(OBJ)
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

demo: build/libvqg.a examples/demo.c
	$(CC) $(CFLAGS) $(CPPFLAGS) examples/demo.c build/libvqg.a -o build/demo $(LDLIBS)
	./build/demo demo.ppm

install: build/libvqg.a
	install -d $(DESTDIR)$(PREFIX)/include $(DESTDIR)$(PREFIX)/lib/pkgconfig
	install -d $(DESTDIR)$(PREFIX)/share/doc/vqgraphies
	cp -R include/vqg include/qeaf include/amber include/vqe.h $(DESTDIR)$(PREFIX)/include/
	install -m 644 build/libvqg.a $(DESTDIR)$(PREFIX)/lib/libvqg.a
	install -m 644 lib/pkgconfig/vqgraphies.pc $(DESTDIR)$(PREFIX)/lib/pkgconfig/vqgraphies.pc
	cp -R docs/. $(DESTDIR)$(PREFIX)/share/doc/vqgraphies/
	install -m 644 README.md PACKAGE.md VERSION $(DESTDIR)$(PREFIX)/share/doc/vqgraphies/
	install -m 644 engine/fonts/NOTICE.md $(DESTDIR)$(PREFIX)/share/doc/vqgraphies/FONT-NOTICE.md

clean:
	rm -rf build demo.ppm
