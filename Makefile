CFLAGS = -m16 -march=i386 -Os -ffreestanding -fno-pie -fno-stack-protector -fno-asynchronous-unwind-tables -Wall -Wextra -Werror
CFATA.SYS: entry.o driver.o driver.ld
	ld -m elf_i386 -T driver.ld entry.o driver.o -o $@
entry.o: entry.S
	as --32 $< -o $@
driver.o: driver.c volume.h cis.h exca.h
test: CFATA.SYS test.c volume.h cis.h exca.h
	$(CC) -Wall -Wextra -Werror test.c -o test
	./test
clean:
	rm -f CFATA.SYS entry.o driver.o test
.PHONY: clean test
