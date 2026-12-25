# control : commands from the PC

`source/components/control` does what `source/scripts/control.py` asks, between the Cybervision's frames. The link is the board's USB-C port (the log's), or TCP port 6565 on the PC (`-control`).

A command is a line of text : a word, then its arguments, with spaces between. Numbers are in hex ; names and data are two hex digits a byte, so nothing needs quoting. The reply is `OK`, perhaps with an answer, or `ERR` and a message. `HELLO` starts it, and turns the log off ; `BYE`, or 10 seconds of silence, ends it.

The commands are listed at the top of `control.c`. `CTLUpdate()` does any that have come in, for up to 20ms ; `CTLIsPaused()` says whether `PAUSE` has stopped the machine. The debugger calls `CTLUpdate()` too while it is stopped, so memory and the registers can be read then.
