# Rezervasyon Sistemi - Makefile
# Derleme: mingw32-make
# Test   : mingw32-make test
# Gercek modullerle: mingw32-make STUBS=0

ifeq ($(origin CC),default)
  CC := gcc
endif
CFLAGS := -std=c99 -Wall -Wextra -g -I.

ifeq ($(OS),Windows_NT)
  EXE := .exe
  RM  := del /Q
else
  EXE :=
  RM  := rm -f
endif

ifeq ($(STUBS),0)
  MODUL_SRCS := kisi1_modul.c kisi2_modul.c
else
  MODUL_SRCS := kisi1_stub.c kisi2_stub.c
endif

HEADERS  := $(wildcard *.h)
APP_BIN  := rezervasyon$(EXE)
TEST_BIN := test_engine$(EXE)

.PHONY: all test run clean

all: $(APP_BIN) $(TEST_BIN)

$(APP_BIN): main.c booking_engine.c $(MODUL_SRCS) $(HEADERS)
	$(CC) $(CFLAGS) main.c booking_engine.c $(MODUL_SRCS) -o $@

$(TEST_BIN): test_engine.c booking_engine.c $(MODUL_SRCS) $(HEADERS)
	$(CC) $(CFLAGS) test_engine.c booking_engine.c $(MODUL_SRCS) -o $@

run: $(APP_BIN)
	./$(APP_BIN) rooms.csv reservations.csv

test: $(TEST_BIN)
	./$(TEST_BIN)

clean:
	-$(RM) $(APP_BIN) $(TEST_BIN)
