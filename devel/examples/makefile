# makefile: builds the examples. The same file works on Retro-DOS and with the make of macOS
# or Linux:
#     make              all programs
#     make calc.com     one program
#     make clean        deletes what was built
# On the Mac screen.h and keyboard.h come from the compiler devel/mac/cc:
#     make CC=~/retro-dos/devel/mac/cc
#
# EXE is .com on Retro-DOS and empty elsewhere. hello and most others need no commands: make
# knows how to get from hello.c to hello.com

PROGRAMS = hello$(EXE) system$(EXE) calc$(EXE) snake$(EXE) crash$(EXE) \
           list$(EXE) keys$(EXE) useshape$(EXE)
LIBRARY  = libshapes.a

all: $(PROGRAMS)

# A program from two files
calc$(EXE): calc.o parser.o
	$(CC) $(LDFLAGS) calc.o parser.o -o $@ -lm

# Both have to be compiled again when the header changes
calc.o parser.o: parser.h

# A library and a program that uses it
$(LIBRARY): shapes.o
	rm -f $@
	$(AR) rcs $@ shapes.o

shapes.o: shapes.h

useshape$(EXE): useshape.c shapes.h $(LIBRARY)
	$(CC) $(CFLAGS) -I. useshape.c -L. -lshapes -o $@

clean:
	rm -f *.o $(PROGRAMS) $(LIBRARY)

.PHONY: all clean
