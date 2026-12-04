BUILD ?= build
PROFILE ?= dev
JOBS ?= 4

.PHONY: all build test conform bench gen count serve web clean

all: build

build:
	@cmake -S . -B $(BUILD) -DCMAKE_BUILD_TYPE=Release >/dev/null
	@cmake --build $(BUILD) -j $(JOBS)

test: build
	./$(BUILD)/tctest

conform: build
	./$(BUILD)/tcconform --profile $(PROFILE)

bench: build
	./$(BUILD)/tcbench --profile $(PROFILE)

count: build
	./$(BUILD)/tcgen count --profile $(PROFILE) --threads $(JOBS)

gen: build
	./$(BUILD)/tcgen digest --profile $(PROFILE)

web:
	cd web && npx tsc -p .

serve: build web
	./$(BUILD)/tilecraftd --profile $(PROFILE) --web web

clean:
	rm -rf $(BUILD) web/dist
