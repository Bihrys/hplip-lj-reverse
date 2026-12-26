CC      := gcc
CFLAGS  := -O2 -fPIC -Wall -Wextra -I jbigkit-2.0
LDFLAGS := -shared

SRCS := lj_reverse.c jbigkit-2.0/jbig.c jbigkit-2.0/jbig_ar.c
TARGET := lj-x86_64.so

all: $(TARGET)

$(TARGET): $(SRCS) hpjbig_wrapper.h jbigkit-2.0/jbig.h jbigkit-2.0/jbig_ar.h
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(SRCS)

check: $(TARGET)
	python3 verify.py /tmp/hp-plugin-extract/lj-x86_64.so ./$(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: all check clean
