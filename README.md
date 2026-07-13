# FocusFlow

FocusFlow is a window management daemon that allows you to define custom actions based on window properties.

## Features

- Automatically detect active windows by class or title
- Map windows to custom actions with start/end commands
- Save/load window mappings to/from JSON configuration files
- GUI configuration tool with tray icon support

## Requirements

- Qt6 (Core, Gui, Widgets, DBus)
- C++17 compatible compiler
- nlohmann/json library

## Building

```sh
mkdir build
cd build
cmake ..
make
```

## Running FocusFlow

```sh
$ focusflow
```

## Configuration

Configuration files are stored in `~/.config/focusflow/`:
- `actions.json`: Contains the list of actions
- `mappings.json`: Contains the window-to-action mappings
