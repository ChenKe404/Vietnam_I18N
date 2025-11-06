import os
import sys
import re

if len(sys.argv) < 2:
    exit(1)

dir = sys.argv[1]
rgx = re.compile(r".*_([0-9]+)")

num = 0
for entry in os.listdir(sys.argv[1]):
    if not os.path.isfile(dir+"/"+entry):
        continue
    i = entry.rfind('.')
    if i < 0: 
        continue
    ext = entry[i:].lower()
    result = rgx.findall(entry[:i])
    if len(result) != 1:
        continue
    id = result[0]
    os.rename(dir+"/"+entry, dir+"/"+id+ext)
    num += 1