import os
import shutil
import sys
os.system("make clean")
os.system("python tools/fsimg.py disk.img format 64M -y")
os.system("python tools/fsimg.py disk.img extract moduletest/")
os.mkdir("moduletest/modstore/")
os.chdir("modules")
print("\nAvailable Modules:")
for m in os.listdir():
    if os.path.isdir(m):
        print(m)
try:
    while True:
        if len(sys.argv) >= 2:
            i = sys.argv[1]
        else:
            i = input(">> ").lower()
        if i == "all":
            for i in os.listdir():
                if os.path.isdir(i):
                    os.chdir(i)
                    os.system("make clean && make")
                    shutil.copy("prog.bin", "../../moduletest/modstore/" + i)
                    os.chdir("..")
            break
        if os.path.isdir(i):
            os.chdir(i)
            os.system("make clean && make")
            shutil.copy("prog.bin", "../../moduletest/modstore/" + i)
            os.chdir("..")
            print("Done, CTRL+C to to run with modules")
        if len(sys.argv) >= 2:
            break
finally:
    os.chdir("..")
    os.system("python tools/fsimg.py disk.img encode -y moduletest/")
    shutil.rmtree("moduletest")
    if len(sys.argv) >= 3:
        os.system("make " + sys.argv[2])
    else:
        os.system("make " + input("make "))