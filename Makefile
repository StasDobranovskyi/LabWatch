IMAGE ?= labwatch-build:lab2

.PHONY: image build clean

image:
	docker build -t $(IMAGE) docker

build: image stamp
	docker run --rm -v "$(CURDIR):/workspace" -w /workspace \
		--user "$(shell id -u):$(shell id -g)" $(IMAGE) \
		make -C firmware all TICK_HZ=$(or $(TICK_HZ),100) KERNEL=$(or $(KERNEL),10.6.2) DIAG=$(or $(DIAG),0) HEAP_BYTES=$(HEAP_BYTES) STACK_CHECK=$(STACK_CHECK) STACK_WORDS=$(STACK_WORDS) VARIANT=$(VARIANT) READY_BITMAP=$(READY_BITMAP)

.PHONY: build-lab3
build-lab3:
	docker run --rm -v "$(CURDIR):/workspace" -w /workspace \
		--user "$(shell id -u):$(shell id -g)" $(IMAGE) \
		make -C baseline/lab3/firmware all

clean:
	$(MAKE) -C firmware clean

.PHONY: check test sanitize coverage test-linux
check:
	python3 tools/check_project.py
test: check
	$(MAKE) -C tests test
sanitize: check
	$(MAKE) -C tests sanitize
test-linux: image
	docker run --rm -v "$(CURDIR):/workspace" -w /workspace --user "$(shell id -u):$(shell id -g)" $(IMAGE) make test sanitize
coverage: image
	docker run --rm -v "$(CURDIR):/workspace" -w /workspace --user "$(shell id -u):$(shell id -g)" $(IMAGE) sh tools/coverage.sh

.PHONY: stamp
stamp:
	python3 tools/stamp.py

.PHONY: build-lab3-observed
build-lab3-observed:
	docker run --rm -v "$(CURDIR):/workspace" -w /workspace \
		--user "$(shell id -u):$(shell id -g)" $(IMAGE) \
		make -C baseline/lab3-observed/firmware all
