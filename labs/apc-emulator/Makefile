.PHONY: serve check standalone

serve:
	python3 -m http.server 8103 --bind 0.0.0.0 --directory web

standalone:
	python3 standalone.py

check: standalone
	node tests/browser.cjs
