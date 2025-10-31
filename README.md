# Block Device Visualizer

A ncurses-based tool to visualize block device data and real-time I/O operations.

## Features

- Graphical representation of block device data ('.' for zero bytes, '#' for non-zero bytes)
- Real-time I/O monitoring with `-a` flag (shows 'R' for reads, 'W' for writes)
- Interactive selection with arrow keys or mouse
- Displays LBA ranges with GB positions in status line
- Resizes dynamically with terminal

## Requirements

- Linux
- ncurses library
- blktrace (for `-a` mode)

## Compilation

```bash
make
```

## Usage

```bash
# Visualize device data
./blockdev_visualizer /dev/sdc

# Monitor real-time I/O
./blockdev_visualizer -a /dev/sdc
```

## Controls

- Arrow keys: Move selection
- Mouse click: Select block
- 'q': Quit

## License

MIT