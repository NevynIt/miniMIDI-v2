.PHONY: serve check

serve:
	python3 -m http.server 8106 --bind 0.0.0.0 --directory web

# Use the running workbench. Keep the two headed timing trials separate.
check:
	mkdir -p build
	node tests/router.cjs
	node tests/browser.cjs
	xvfb-run -a node tests/timing.cjs 2>build/chromium.log || { tail -20 build/chromium.log; exit 1; }
	xvfb-run -a node tests/timing.cjs --render 2>build/render.log || { tail -20 build/render.log; exit 1; }
