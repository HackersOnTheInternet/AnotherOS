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
make clean && make run
```
### (fish, because one of our contributors use fish)
```fish
./setup-limine.fish
make clean && make run
```
## after, the ISO will be in build/os.iso
