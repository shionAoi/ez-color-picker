BLOOD ?= $(shell command -v blood 2>/dev/null || echo $(HOME)/.blood/bin/blood)
APP_NAME := ez-color-picker
BUILD_DIR := build
DIST_DIR := dist
BIN := $(BUILD_DIR)/$(APP_NAME)

.PHONY: all check test build screenshots deb appimage apt-repo verify-apt-repo setup-apt publish-apt verify-live-apt package clean

all: build

check:
	$(BLOOD) check

test:
	$(BLOOD) test

build:
	mkdir -p $(BUILD_DIR)
	$(BLOOD) build ez_color_picker.main -o $(BIN)

screenshots: build
	mkdir -p docs/screenshots
	EZCP_CAPTURE_DIR=docs/screenshots ./$(BIN) --editor

deb: build
	bash packaging/build-deb.sh

appimage: build
	bash packaging/build-appimage.sh

apt-repo: deb
	bash packaging/build-apt-repo.sh

verify-apt-repo: apt-repo
	bash packaging/verify-apt-repo.sh

setup-apt publish-apt: check test deb
	bash packaging/publish-apt.sh $@

verify-live-apt:
	APT_VERIFY_URL=https://apt.deztyn.com bash packaging/verify-apt-repo.sh

package: deb appimage apt-repo

clean:
	rm -rf $(BUILD_DIR) $(DIST_DIR)
