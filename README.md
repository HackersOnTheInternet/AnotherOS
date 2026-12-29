# OLD REPO USE [this](https://git.hackerontheinter.net/HackersOnTheInternet/AoS_modules) REPO

# A simple os written using Limine
## I wrote this in like one day lmao
## I used some ai for debugging and learning because the docs didn't include limine.h and tutorials didn't get me anywhere oh and for the Makefile I used ai :/
### PRs welcome at all times
### PR/MR rules:
### Must have a clear fix and/or addition of features to the kernel
### Must be verified for compilation
### The reason for the PR/MR must be made clear in the PR/MR
### That's it.
## Making
### (bash)
```bash
./setup-limine.bash
./setup-bssl.bash
python tools/mkmod.py modman run
```
### (fish, because one of our contributors use fish)
```fish
./setup-limine.fish
./setup-bssl.bash
python tools/mkmod.py modman run
```
## after, the ISO will be in build/os.iso
### you do not need the "run" at the end, that will open a QEMU window. To get more modules, run modman
## Tools (tools/)
### fsimg.py
Interact with the filesystem
```
Commands:
  python fsimg.py disk.img format [SIZE]     erase and format (SIZE like 64M, 1G; creates
                                             the image if it is missing)
  python fsimg.py disk.img ls [PATH]
  python fsimg.py disk.img tree [PATH]
  python fsimg.py disk.img cat PATH
  python fsimg.py disk.img get PATH [LOCAL]  copy a file or folder out of the image
  python fsimg.py disk.img put LOCAL [PATH]  copy a file or folder into the image
  python fsimg.py disk.img mkdir PATH
  python fsimg.py disk.img rm [-r] PATH
  python fsimg.py disk.img extract FOLDER    dump the whole disk into a new/empty folder
  python fsimg.py disk.img encode [-y] FOLDER  make the disk match FOLDER exactly
                                             (files you deleted there are deleted on the disk)
  python fsimg.py disk.img info
  python fsimg.py disk.img check             look for damage
```
If this fails and `format_disk` (and by extention `disk_test`, both in `disk.cpp`) is on, you can see by it formatting the disk
