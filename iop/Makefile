IOP_BIN = mictest.irx
IOP_OBJS = mictest.o imports.o
IOP_CFLAGS += -I../common

all: $(IOP_BIN)

clean:
	rm -rf obj $(IOP_BIN) *.elf

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.iopglobal
