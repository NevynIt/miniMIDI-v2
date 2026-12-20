OUT := ../build/r11
.PHONY: build run check bundle
build:
	python3 prepare.py
run: build
	cd $(OUT) && node server.mjs
check: build
	cd $(OUT) && node unit.mjs && node browser.cjs
bundle: build
	python3 bundle.py
