# The remote's display in the terminal: make -C sim run
OUT = ../.pio/sim
U8G2 = ../.pio/libdeps/remote/U8g2/src
CLIB = $(wildcard $(U8G2)/clib/*.c)
OBJECTS = $(patsubst $(U8G2)/clib/%.c,$(OUT)/clib/%.o,$(CLIB))
SOURCES = main.cpp ../lib/ui/ui.cpp ../lib/screen/screen.cpp ../lib/link/link.cpp ../lib/link/siphash.cpp ../lib/unit/unit.cpp
HEADERS = $(wildcard ../lib/*/*.hpp ../include/*.hpp)

.PHONY: all run
all:
	@test -d $(U8G2) || (cd .. && pio pkg install -e remote)
	@$(MAKE) --no-print-directory $(OUT)/sim
run: all
	@$(OUT)/sim

$(OUT)/sim: $(SOURCES) $(HEADERS) $(OBJECTS) Makefile
	$(CXX) -std=gnu++11 -O1 -Wall -Wextra -I../lib/model -I../lib/link -I../lib/unit -I../lib/ui -I../lib/screen -I../include -I$(U8G2) $(SOURCES) $(OBJECTS) -o $@
$(OUT)/clib/%.o: $(U8G2)/clib/%.c
	@mkdir -p $(@D)
	@$(CC) -O0 -w -c $< -o $@
