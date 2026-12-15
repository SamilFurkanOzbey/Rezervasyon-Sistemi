# Rezervasyon Sistemi - Makefile
# Derleme: mingw32-make
# Test   : mingw32-make test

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

MODUL_SRCS := kisi1_modul.c kisi2_modul.c
GUI_SRCS   := salon_paneli.c
HEADERS    := $(wildcard *.h)
APP_BIN    := rezervasyon$(EXE)
TEST_BIN   := test_engine$(EXE)
TEST1_BIN  := test_kisi1$(EXE)
TEST2_BIN  := test_kisi2$(EXE)

.PHONY: all test run clean

all: $(APP_BIN) $(TEST_BIN)

$(APP_BIN): main.c booking_engine.c $(MODUL_SRCS) $(GUI_SRCS) $(HEADERS)
	$(CC) $(CFLAGS) main.c booking_engine.c $(MODUL_SRCS) $(GUI_SRCS) -o $@

$(TEST_BIN): test_engine.c booking_engine.c $(MODUL_SRCS) $(HEADERS)
	$(CC) $(CFLAGS) test_engine.c booking_engine.c $(MODUL_SRCS) -o $@

$(TEST1_BIN): kisi1_modul.c kisi1_sozlesme.h common.h
	$(CC) $(CFLAGS) -DTEST_KISI1 kisi1_modul.c -o $@

$(TEST2_BIN): kisi2_modul.c kisi2_sozlesme.h common.h
	$(CC) $(CFLAGS) -DTEST_KISI2 kisi2_modul.c -o $@

run: $(APP_BIN)
	"./$(APP_BIN)" rooms.csv reservations.csv

test: $(TEST1_BIN) $(TEST2_BIN) $(TEST_BIN)
	"./$(TEST1_BIN)"
	"./$(TEST2_BIN)"
	"./$(TEST_BIN)"

clean:
	-$(RM) $(APP_BIN) $(TEST_BIN) $(TEST1_BIN) $(TEST2_BIN)
