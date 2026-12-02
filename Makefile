CC       ?= cc
CPPFLAGS ?= -Isrc
CFLAGS   ?= -std=c11 -Wall -Wextra
LDFLAGS  ?=
LDLIBS   ?=

ifeq ($(OS),Windows_NT)
EXE := .exe
endif

SRC    := src/main.c src/argparse.c
OBJ    := $(SRC:.c=.o)
DEP    := $(OBJ:.o=.d)
TARGET := stego$(EXE)

DEPFLAGS = -MMD -MP

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

%.o: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(DEPFLAGS) -c -o $@ $<

clean:
	$(RM) $(OBJ) $(DEP) stego stego.exe

-include $(DEP)
