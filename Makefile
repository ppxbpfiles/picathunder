CC64 := x86_64-w64-mingw32-gcc
WINDRES64 := x86_64-w64-mingw32-windres
LJP_VER := 3.2.2
LJP_DIR := third_party/libjpeg-turbo
SQLITE_DIR := third_party/sqlite3
VERSION ?= v0.1.7
BUILD_DATE := $(shell date '+%Y-%m-%d %H:%M')
VER_CSV := $(shell echo '$(VERSION)' | sed -E 's/^[^0-9]*([0-9]+)\.([0-9]+)\.([0-9]+).*/\1,\2,\3,0/')
VER_HDR := build/version_info.h
CFLAGS := -O2 -Wall -Wextra -Wno-cast-function-type -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0601 -municode -Ibuild -I$(LJP_DIR)/include -I$(SQLITE_DIR)
SQLITE_CFLAGS := -O2 -w -DSQLITE_THREADSAFE=1 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_OMIT_DEPRECATED -DSQLITE_DEFAULT_MEMSTATUS=0
LDFLAGS := -mwindows -static-libgcc
LIBS := $(LJP_DIR)/lib64/libturbojpeg.a -lgdi32 -luser32 -lcomdlg32 -lcomctl32 -lshell32 -lole32 -loleaut32 -luuid -lwindowscodecs -lmsimg32 -lmscms

SRCS := src/main.c src/lang.c src/img_loader.c src/img_cache.c src/pic_thunder.c src/fx_info.c src/xmp_rating.c src/zip_reader.c src/pdf_reader.c src/folder_tree.c src/filer_mode.c src/migemo_search.c src/color_mgmt.c src/d2d_renderer.c src/img_edit.c src/settings_dlg.c src/shell_menu.c src/gamepad.c
SQLITE_OBJ := build/sqlite3.o
RES_OBJ := build/picathunder_res.o
TARGET := build/picathunder.exe

.PHONY: all clean deps dist FORCE

all: $(TARGET)

FORCE:

deps:
	@mkdir -p $(LJP_DIR)/include $(LJP_DIR)/lib64
	@tmp=$$(mktemp -d); \
	trap 'rm -rf "$$tmp"' EXIT; \
	base="https://github.com/libjpeg-turbo/libjpeg-turbo/releases/download/$(LJP_VER)"; \
	curl -fsSL -o "$$tmp/x64.exe" "$$base/libjpeg-turbo-$(LJP_VER)-gcc-x64.exe"; \
	7z x -y -o"$$tmp/x64" "$$tmp/x64.exe" "include/turbojpeg.h" "lib/libturbojpeg.a" "doc/LICENSE.md" "doc/README.ijg" >/dev/null; \
	cp "$$tmp/x64/include/turbojpeg.h" "$(LJP_DIR)/include/turbojpeg.h"; \
	cp "$$tmp/x64/lib/libturbojpeg.a" "$(LJP_DIR)/lib64/libturbojpeg.a"; \
	cp "$$tmp/x64/doc/LICENSE.md" "$(LJP_DIR)/LICENSE.md"; \
	cp "$$tmp/x64/doc/README.ijg" "$(LJP_DIR)/README.ijg"

build:
	mkdir -p build

$(SQLITE_OBJ): $(SQLITE_DIR)/sqlite3.c $(SQLITE_DIR)/sqlite3.h | build
	$(CC64) $(SQLITE_CFLAGS) -c $< -o $@

$(VER_HDR): FORCE | build
	@printf '#define PICATHUNDER_VERSION "%s"\n#define PICATHUNDER_BUILD_DATE "%s"\n#define PICATHUNDER_VER_NUM %s\n' \
		'$(VERSION)' '$(BUILD_DATE)' '$(VER_CSV)' > $@

$(RES_OBJ): src/picathunder.rc src/picathunder.ico $(VER_HDR) | build
	$(WINDRES64) -Ibuild $< -O coff -o $@

$(TARGET): $(SRCS) $(VER_HDR) $(SQLITE_OBJ) $(RES_OBJ) src/lang.h src/img_loader.h src/img_cache.h src/pic_thunder.h src/fx_info.h src/xmp_rating.h src/zip_reader.h src/pdf_reader.h src/folder_tree.h src/filer_mode.h src/migemo_search.h src/color_mgmt.h src/img_edit.h src/settings_dlg.h src/shell_menu.h src/gamepad.h $(LJP_DIR)/lib64/libturbojpeg.a | build
	$(CC64) $(CFLAGS) $(LDFLAGS) -o $@ $(SRCS) $(SQLITE_OBJ) $(RES_OBJ) $(LIBS)
	x86_64-w64-mingw32-strip --strip-unneeded $@

dist: all
	@mkdir -p dist
	@stage=$$(mktemp -d); \
	trap 'rm -rf "$$stage"' EXIT; \
	mkdir -p "$$stage/third_party/libjpeg-turbo"; \
	cp $(TARGET) help_ja.html help_en.html README.md README_en.md LICENSE THIRD_PARTY_LICENSES.md "$$stage/"; \
	cp $(LJP_DIR)/LICENSE.md $(LJP_DIR)/README.ijg "$$stage/third_party/libjpeg-turbo/"; \
	rm -f "dist/picathunder-$(VERSION).zip"; \
	(cd "$$stage" && 7z a -tzip -mx=9 "$(CURDIR)/dist/picathunder-$(VERSION).zip" . >/dev/null); \
	echo "Created dist/picathunder-$(VERSION).zip"

clean:
	rm -rf build dist
