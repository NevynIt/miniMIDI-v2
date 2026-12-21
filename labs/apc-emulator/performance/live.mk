# The web demo uses the same score, state machine and synth as the UF2s.
.PHONY: live live-firmware check-live
live:
	bash performance/build.sh web
live-firmware: live
	bash performance/build.sh pico
	python3 performance/check.py
check-live: live
	bash performance/build.sh native
	node performance/parity.cjs
	node performance/browser.cjs
	node tests/octave.cjs
ifneq (,$(wildcard $(EMXX)))
serve: live
endif
