# Terminal Text Editor (TUI)

> **Status:** Work in Progress

A terminal-based text editor written in **C** to understand how modern text editors work internally. Instead of relying on the terminal's built-in line editing, this project implements its own text buffer, cursor management, and editing engine from scratch using ANSI escape sequences and raw terminal mode.


## Features

### Implemented

* Raw terminal mode(non cannonical mode)
* Event-driven keyboard input
* Custom cursor implementation
* Document buffer
* Character insertion
* Backspace support
* Enter key (line splitting)
* Line merging
* ANSI escape sequence based rendering
* Partial screen redraws

### In Progress

* Viewport scrolling
* Vertical cursor scrolling

### Planned

* Horizontal scrolling
* Open existing files
* Save files
* Status bar
* Home / End keys
* Page Up / Page Down
* Search
* Syntax highlighting
* Undo / Redo

## Project Goals

This project is being built to understand the internal architecture of terminal text editors rather than simply using existing libraries.

The focus is on implementing:

* Document buffer management
* Cursor algorithms
* Viewport rendering
* Terminal rendering
* File handling
* Event-driven programming

## Architecture

```text
Keyboard(read each key)
    │
    ▼
Raw Terminal Input
    │
    ▼
Event Loop(Engine)
    │
    ▼
Editor State
(Buffer + Cursor + Viewport)
    │
    ▼
Renderer(buffer or line)
    │
    ▼
ANSI Escape Sequences
    │
    ▼
Terminal
```

## Data Representation

The document is stored as an in-memory buffer where each element represents a line of text.

The editor maintains its own cursor position independently of the terminal's cursor.

Rendering is performed using ANSI escape sequences rather than relying on the terminal's default text editing behavior.

## Current Progress

* ✅ Editing engine implemented
* ✅ Buffer manipulation completed
* ✅ Cursor movement implemented
* ✅ Character insertion completed
* ✅ Enter and Backspace behavior implemented
*    Viewport scrolling in progress

## Learning Objectives

Building this project is helping me understand:

* Terminal programming
* ANSI escape sequences
* Raw terminal mode
* Buffer management
* Cursor algorithms
* Event-driven architecture
* Text editor internals
* State management
* Systems programming concepts

## Future Roadmap

* [ ] Complete viewport scrolling
* [ ] Horizontal scrolling
* [ ] File loading
* [ ] File saving
* [ ] Status bar
* [ ] Search functionality
* [ ] Syntax highlighting
* [ ] Undo / Redo

## License

This project is open source and available under the MIT License.
