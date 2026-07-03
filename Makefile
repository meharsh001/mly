all:
	mkdir -p ./build/bin/
	gcc mly.c -lncursesw -fsanitize=address -o ./build/bin/mly && ./build/bin/mly 2> err.log