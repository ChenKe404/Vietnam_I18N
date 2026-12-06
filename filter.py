import os
import sys
import re

if len(sys.argv) < 2:
    exit(1)

dir = sys.argv[1]
rgx = re.compile(r".*L([0-9]).*")   # 匹配语言
rgx1 = re.compile(r".*R([0-9]+).*") # 匹配ID

num = 0
for entry in os.listdir(sys.argv[1]):
    filename = dir+"/"+entry
    if not os.path.isfile(filename):
        continue
    i = entry.rfind('.')
    if i < 0: 
        continue
    name = entry[:i]
    result = rgx.findall(name)
    if len(result) > 0 and int(result[0]) > 0:  # 删掉英语之外的语言
        os.remove(filename) 
        continue
        
    result = rgx1.findall(name)
    if len(result) != 1:
        id = name
    else:
        id = result[0]
    if os.path.isfile(dir+"/../done/"+id+".wav") or os.path.isfile(dir+"/../exclude/"+id+".wav"): # 已完成或已排除的直接删掉
        os.remove(filename) 
    else:
        os.rename(filename, dir+f"/{num}_"+id+".wav")
        num += 1