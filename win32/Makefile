# assumes w64devkit or mingw environment

# linux detected? autoset the cross compiler flags
# and the ldflags to static because some mingw32 cross compilers
# autolink the winpthread dll causing a dll is missing error
ifeq ($(shell uname -s),Linux)
CROSS_COMPILE = x86_64-w64-mingw32-
LDFLAGS += -static
endif
ifeq ($(DEBUG),)
LDFLAGS += -mwindows
endif

ifeq ($(NO_GDIPLUS),)
CFLAGS += -DUSE_GDIPLUS
LDFLAGS += -lgdiplus
endif

CFLAGS += -Wall -Wextra 

CC = $(CROSS_COMPILE)gcc
WINDRES = $(CROSS_COMPILE)windres
STRIP = $(CROSS_COMPILE)strip

all: googleballs.exe

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

%.r.o: %.rc
	$(WINDRES) $< $@

googleballs.unstripped.exe: balls.o balls.r.o
	$(CC) $(CFLAGS) -o $@ $^ -Os -lgdi32 $(LDFLAGS)

googleballs.exe: googleballs.unstripped.exe
	$(STRIP) -s -x -o $@ $<

.PHONY: clean
clean:
	rm *.o *.exe
