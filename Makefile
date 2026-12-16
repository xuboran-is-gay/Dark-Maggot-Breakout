# 暗蛆突围 — C++17 + SDL2, no external assets.
CXX      := /usr/bin/g++
CXXFLAGS ?= -std=c++17 -O2 -g -Wall -Wextra -Wno-unused-parameter
CPPFLAGS := -Isrc -Ithird_party/SDL2 -MMD -MP
LDFLAGS  :=
LDLIBS   := -Wl,-l:libSDL2-2.0.so.0 -lm

SRCS := $(wildcard src/*.cpp)
OBJS := $(patsubst src/%.cpp,build/%.o,$(SRCS))
DEPS := $(OBJS:.o=.d)
TARGET := build/maggot

.PHONY: all run clean font shots package

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

build/%.o: src/%.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

font:
	python3 tools/gen_font.py

shots: $(TARGET)
	@mkdir -p docs/screens
	./$(TARGET) --shot hub docs/screens/hub.bmp
	./$(TARGET) --map 0 --shot deploy docs/screens/deploy.bmp
	./$(TARGET) --map 0 --shot deploy_loadout docs/screens/deploy_loadout.bmp
	./$(TARGET) --map 0 --shot deploy_knife docs/screens/deploy_knife.bmp
	./$(TARGET) --shot stash docs/screens/stash.bmp
	./$(TARGET) --shot missions docs/screens/missions.bmp
	./$(TARGET) --shot shop docs/screens/shop.bmp
	./$(TARGET) --shot shop_armor docs/screens/shop_armor.bmp
	./$(TARGET) --shot shop_bag docs/screens/shop_bag.bmp
	./$(TARGET) --shot shop_supply docs/screens/shop_supply.bmp
	./$(TARGET) --shot settings docs/screens/settings.bmp
	./$(TARGET) --shot settings_touch docs/screens/settings_touch.bmp
	./$(TARGET) --map 0 --shot raid docs/screens/raid.bmp
	./$(TARGET) --map 0 --shot raid_touch docs/screens/raid_touch.bmp
	./$(TARGET) --map 0 --shot knife docs/screens/knife.bmp
	./$(TARGET) --map 0 --shot map docs/screens/map.bmp
	./$(TARGET) --map 0 --shot pause docs/screens/pause.bmp
	./$(TARGET) --shot result docs/screens/result.bmp
	@for f in docs/screens/*.bmp; do magick "$$f" "$${f%.bmp}.png"; done
	@rm -f docs/screens/*.bmp

clean:
	rm -rf build/*.o build/*.d build/maggot build/maggot.exe

# 一键打 Linux 发行包到 builds/（更新器靠这个文件名下载安装）：
#   make package  ->  builds/Dark-Maggot-Breakout-linux-x86_64.zip
PKG_LINUX := Dark-Maggot-Breakout-linux-x86_64
package: $(TARGET)
	@mkdir -p builds build/pkg/$(PKG_LINUX)/assets
	cp -f $(TARGET) build/pkg/$(PKG_LINUX)/maggot
	@strip --strip-all build/pkg/$(PKG_LINUX)/maggot 2>/dev/null || true
	cp -f assets/font.bin build/pkg/$(PKG_LINUX)/assets/font.bin
	cp -f LICENSE build/pkg/$(PKG_LINUX)/LICENSE
	cp -f README.md build/pkg/$(PKG_LINUX)/README.md
	cp -f "README(by dsh).md" "build/pkg/$(PKG_LINUX)/README(by dsh).md"
	printf '#!/bin/sh\ncd "$$(dirname "$$0")"\nexec ./maggot "$$@"\n' > build/pkg/$(PKG_LINUX)/run.sh
	chmod +x build/pkg/$(PKG_LINUX)/run.sh
	printf '暗蛆突围 Linux x86_64\n=====================\n运行：./run.sh  或  ./maggot\n依赖：x86_64 Linux + SDL2 运行库 (libSDL2-2.0.so.0)\n存档：save.dat 写在可执行文件同目录\n字体：assets/font.bin 必须与 maggot 保持相对路径\n' > build/pkg/$(PKG_LINUX)/README-Linux.txt
	@rm -f builds/$(PKG_LINUX).zip
	@cd build/pkg && zip -qr ../../builds/$(PKG_LINUX).zip $(PKG_LINUX)
	@echo ">> Linux 发行包: builds/$(PKG_LINUX).zip"
	@ls -l builds/$(PKG_LINUX).zip

-include $(DEPS)
