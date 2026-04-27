
pngtool: main.c
	gcc main.c -o pngtool -lpng

clean:
	rm -f *.o pngtool
