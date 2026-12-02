SRC = ../../src
CFLAGS = -std=c11 -Wall -Wextra -Werror -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -I$(SRC)
SAMPLE_SIZE = 70000

all: test

host_test: main.c $(SRC)/image.c $(SRC)/appinst.h
	clang $(CFLAGS) -o $@ main.c $(SRC)/image.c

sample.bin:
	python3 -c "import random; r = random.Random(7); open('$@', 'wb').write(bytes(r.choice(b'CEagle\0\x81') for _ in range($(SAMPLE_SIZE))))"

sample.zx7: sample.bin
	convbin -l 1 -j bin -i $< -k bin -c zx7 -o $@

test: host_test sample.zx7
	./host_test

clean:
	rm -f host_test sample.bin sample.zx7

.PHONY: all test clean
