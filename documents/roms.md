# ROMs

The Cybervision needs one. It isn't in the repository, or built in.

## Where it goes

**`/systems/roms/cybervision/cybervision2001.bin` on the SD card.** Make the two directories, and put it there.

- If it is missing, or is the wrong size, the display says so. It starts by itself when it is there.
- Or send it from the PC to a board that is running, even one that is waiting for it : `python3 source/scripts/control.py roms`.
- **On the PC** the "SD card" is the `-storage` directory, so it is `systems/roms/cybervision/` in that. If it isn't there, `build/roms/cybervision/`, beside the program, is looked in. That is where `getroms.py` puts it.

## What is needed

| File | Bytes | What it is | SHA-256 |
| --- | --- | --- | --- |
| `cybervision2001.bin` | 1024 | The CDP1834 mask ROM, by John Powers of ARI, 1977 | `3b9145d1866c676de6ba21aa003a14f51cbd5cda3ebedc7c53eaaa48eb65f987` |

## Getting it

- **From your own Cybervision.**
- No place was found that is known to be allowed to give it away.

If you have it under another name, or in a zip file, this finds it by its SHA-256, and puts it in `build/roms/cybervision` with the right name :

```
python3 source/scripts/getroms.py <directory or .zip>
```

## The tapes

They aren't here either. A recording (`.wav`) can be used as it is, or made into a `.cvt` of a few K : `components/cvtape.md`.

## May they be published?

Nothing was found that says so. The ROM and the programs were ARI's and Montgomery Ward's.
