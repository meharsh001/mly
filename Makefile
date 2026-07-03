all:
	mkdir -p ./build/bin/
	gcc mly.c -g -lncursesw -fsanitize=address -o ./build/bin/mly && ./build/bin/mly 2> err.log

release:
	mkdir -p ./build/bin/
	gcc mly.c -ggdb -O0 -lncursesw -Wall -Wextra -pedantic -o ./build/bin/mly && ./build/bin/mly 2> err.log

install:
	sudo cp ./build/bin/mly /usr/bin/mly