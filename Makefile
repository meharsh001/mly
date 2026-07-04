.ONESHELL:

all:
	mkdir -p ./build/bin/
	gcc mly.c -g -lncursesw -fsanitize=address -o ./build/bin/mly && ./build/bin/mly 2> err.log

# Address Sanitizer actually makes bugs of its own, so we should test without it.
debug:
	mkdir -p ./build/bin/
	gcc mly.c -ggdb -O0 -lncursesw -Wall -Wextra -pedantic -o ./build/bin/mly && ./build/bin/mly 2> err.log

release:
	mkdir -p ./build/bin/
	gcc mly.c -lncursesw -Wall -Wextra -pedantic -Os -o ./build/bin/mly
	ls -lh ./build/bin/

install:
	if [ -z "$$DESTDIR" ]; then echo "installing to default location..."; sudo cp ./build/bin/mly /usr/bin/mly ; exit; fi;

	echo "installing to $$DESTDIR/bin/mly"
	sudo cp ./build/bin/mly $$DESTDIR/bin/mly