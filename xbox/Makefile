SHELL := /bin/bash
PYTHON ?= python3
GAME_ROOT ?= $(abspath ..)
BUILD ?= $(abspath build)
.PHONY: all check check-video-hal stage sdk-libs
all: stage
	bash tools/build.sh "$(BUILD)" "$(GAME_ROOT)"
stage:
	$(PYTHON) tools/prepare.py --root "$(GAME_ROOT)" --stage "$(BUILD)/stage" $(if $(filter 1,$(LOCAL_COOP)),--local-coop)
check:
	$(PYTHON) tools/prepare.py --root "$(GAME_ROOT)" $(if $(filter 1,$(LOCAL_COOP)),--local-coop)
	bash tools/host-check.sh
	$(PYTHON) tools/test-pack-xbox-data.py
	$(PYTHON) tools/test-install-check.py
check-video-hal:
	@test -n "$(NXDK_DIR)" || { echo 'Set NXDK_DIR to the pinned checkout.' >&2; exit 2; }
	$(PYTHON) tools/test-video-hal.py "$(NXDK_DIR)"
sdk-libs:
	@test -n "$(NXDK_DIR)" || { echo 'Set NXDK_DIR to your nxdk checkout.' >&2; exit 2; }
	$(MAKE) -C "$(NXDK_DIR)/samples/sdl" NXDK_DIR="$(NXDK_DIR)" all
