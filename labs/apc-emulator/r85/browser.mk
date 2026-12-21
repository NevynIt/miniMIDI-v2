# The lab launcher serves the R85 simulator with no access to the probe.
serve: $(if $(wildcard $(EMXX)),web/r85/trial.js)

web/r85/trial.js: r85/main.cpp r85/protocol.hpp r85/surface.hpp r85/banks.inc r66/ram.hpp r66/files.hpp r68/picker.hpp
	mkdir -p web/r85
	$(EMXX) -std=c++17 -Wall -Wextra -Werror -fno-exceptions -fno-rtti -Oz $< --no-entry \
		-sSINGLE_FILE=1 -sENVIRONMENT=web,node -sMODULARIZE=1 -sEXPORT_NAME=R85Trial \
		-sFILESYSTEM=0 -sEXPORTED_RUNTIME_METHODS=cwrap -o $@

.PHONY: check-r85
check-r85: web/r85/trial.js $(ENGINE)
	bash r85/build.sh native
	python3 -B r85/cases.py
	node r85/check.cjs
	node r85/banks.cjs
	python3 -B r85/analyze.py
	node r85/browser.cjs
