CC = gcc
CFLAGS = -lncurses
TARGET = blockdev_visualizer

all: $(TARGET)

$(TARGET): blockdev_visualizer.c
	$(CC) -o $@ $< $(CFLAGS)

clean:
	rm -f $(TARGET)