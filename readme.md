# .mly

This is my opinionated, weird, and work-in-progress text editor that sits at ~1K lines of C at the time of writing. Currently it's kinda barebones, but gets the job done.

> Fun fact: this README was written using .mly!

It sits at a whopping ~27K in size and can do the following:
- Command execution (if `LET_ME_SHOOT_MY_OWN_FOOT == 1`)
- reading a new file without leaving the app via `read [file]`
- "mouse support" (for the brave)
- automatically use bracketed paste if supported (SIGNIFICANTLY FASTER).
- saving of files using regular shortcuts (ctrl-s)
- navigation and editing using the home/del/end/pgup/pgdown keys.
- probably more but idk what to put here

**Note:** mly is currently dependent on being on a POSIX system (Mac/BSD/Linux) with ncurses. This can be addressed by changing a couple tiny things, but I don't have a windows machine anyways.

# Compilation

This can be compiled (for actual use) in Make using `make release`.

To compile and run the dev version, use regular `make`

# Installation

The binary in `./build/bin/mly` will be copied to `/usr/mly` when using `make install`.

# Development Notes

While `mly` is stable for the most part, there may be some bugs here and there. I haven't personally had any real issues yet, though.

mouse mode is pretty unintuitive, and only really exists as a proof-of-concept. This is kinda due to problems with ncurses.