CC = cc
CPPFLAGS += -D_POSIX_C_SOURCE=200809L
CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -O2
TEAM_SRC := $(filter-out src/main.c src/config.c src/run.c,$(wildcard src/*.c src/common/*.c))
HEADERS := $(wildcard src/*.h src/common/*.h)

# team.c, team.h sözleşmesini sağladığında normal çalıştırma da derlenir.
ifneq ($(wildcard src/team.c),)
CPPFLAGS += -DTEAM_READY
endif

.PHONY: all clean
all: sistem

sistem: src/main.c src/config.c src/run.c $(TEAM_SRC) $(HEADERS) Makefile
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread src/main.c src/config.c $(if $(wildcard src/team.c),src/run.c) $(TEAM_SRC) $(LDFLAGS) $(LDLIBS) -o $@

clean:
	$(RM) sistem
