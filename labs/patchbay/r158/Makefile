OUT ?= ../build-r158
FLAGS = -Wall -Wextra -Werror -fno-exceptions -fno-rtti
C17 = -std=c++17 $(FLAGS)
SAN = -O1 -g -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all
HEADERS = adapters.hpp graph.hpp maps.hpp project.hpp
.PHONY: check sanitize
$(OUT):
	mkdir -p $@
$(OUT)/%: %.cpp $(HEADERS) Makefile | $(OUT)
	$(CXX) $(C17) -O2 $< -o $@
check: $(OUT)/maps_test $(OUT)/tests $(OUT)/example
	$(OUT)/maps_test
	$(OUT)/tests
	$(OUT)/example
sanitize: | $(OUT)
	$(CXX) $(C17) $(SAN) tests.cpp -o $(OUT)/tests-san
	$(OUT)/tests-san
