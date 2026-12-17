# Build:  make        Run tests: make test        Demos: make demo        Benchmark: make bench
CC      ?= gcc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -pedantic
SRC      = main.c matrix.c capsys.c tests.c

acm: $(SRC) acm.h
	$(CC) $(CFLAGS) -o acm $(SRC)

test: acm
	./acm test

demo: acm
	@for f in examples/*.txt; do echo "=================== $$f"; ./acm run $$f; done

bench: acm
	./acm bench

clean:
	rm -f acm
.PHONY: test demo bench clean
