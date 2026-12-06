import os
import sys
import re

if len(sys.argv) < 2:
    exit(1)

dir = sys.argv[1]

num = 0
for entry in os.listdir(sys.argv[1]):
    if not os.path.isfile(dir+"/"+entry):
        continue
    i = entry.rfind('.')
    if i < 0: 
        continue
    ext = entry[i:].lower()
    if ext != '.wav':
        continue
    name = entry[:i]
    rgx = re.compile(r".*R([0-9]+).*")
    result = rgx.findall(name)
    if len(result) != 1:
        continue
    name = dir+"/"+result[0]+f"_{num}"
    i = entry.rfind('.')
    if i > 0:
        try: os.rename(dir+"/"+entry[:i]+".cksub", name+".cksub")
        except: {}
    os.rename(dir+"/"+entry, name+".wav")
    num += 1