# make            builds dist/AOC4-Filler.exe
# make test       runs the tests on Linux, with checks for memory errors
# make wintest    builds the test programs for Windows: obj/tests.exe and obj/uitests.exe
# Needs: g++, zlib, and for Windows g++-mingw-w64-i686-posix and libz-mingw-w64-dev.
CROSS ?= i686-w64-mingw32-
WCXX = $(CROSS)g++-posix
WINDOWS = $(wildcard app/core/*.cpp app/read/*.cpp app/write/*.cpp)
PORTABLE = $(filter-out %_win.cpp,$(WINDOWS))
UI = $(filter-out app/ui/main.cpp,$(wildcard app/ui/*.cpp))
RES = $(wildcard app/res/*) app/ui/app.ico app/ui/app.manifest

FLAGS = -std=c++20 -Wall -Wextra -MMD
WFLAGS = $(FLAGS) -Os -g1 -fno-strict-aliasing -ffunction-sections -fdata-sections -DUNICODE -D_UNICODE -DNOMINMAX -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -Wno-cast-function-type -Wno-non-virtual-dtor
WLINK = -static -Wl,--gc-sections -lz -lgdiplus -lcomctl32 -lcomdlg32 -lole32 -loleaut32 -luuid -lshell32 -lws2_32 -lwindowscodecs -lgdi32 -luser32 -ladvapi32
LFLAGS = $(FLAGS) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -DAOC_RES='"$(CURDIR)/app/res"'

wobj = $(patsubst app/%.cpp,obj/win/%.o,$(1))
lobj = $(patsubst app/%.cpp,obj/linux/%.o,$(1))

dist/AOC4-Filler.exe: $(call wobj,$(WINDOWS) $(UI) app/ui/main.cpp) obj/win/app.res
	@mkdir -p dist
	$(WCXX) -s -municode -mwindows -o $@ $^ $(WLINK)

wintest: obj/tests.exe obj/uitests.exe
obj/tests.exe: $(call wobj,$(WINDOWS) app/test/tests.cpp app/test/ocr_win.cpp) obj/win/app.res
	$(WCXX) -o $@ $^ $(WLINK)
obj/uitests.exe: $(call wobj,$(WINDOWS) $(UI) app/test/uitests.cpp) obj/win/app.res
	$(WCXX) -o $@ $^ $(WLINK)

obj/win/app.res: app/app.rc $(RES)
	@mkdir -p $(dir $@)
	$(CROSS)windres -I app app/app.rc -O coff -o $@
obj/win/%.o: app/%.cpp
	@mkdir -p $(dir $@)
	$(WCXX) $(WFLAGS) -c $< -o $@
obj/linux/%.o: app/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(LFLAGS) -c $< -o $@
obj/linux/tests: $(call lobj,$(PORTABLE) app/test/tests.cpp app/test/ocr_none.cpp)
	$(CXX) $(LFLAGS) -o $@ $^ -lz

test: obj/linux/tests
	./obj/linux/tests obj/work
	sh app/test/privacy.sh

.PHONY: test wintest
-include $(shell find obj -name '*.d' 2>/dev/null)
