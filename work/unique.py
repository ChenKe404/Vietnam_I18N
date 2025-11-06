import os
import sys
import re

if len(sys.argv) < 2:
    exit(1)

dir = sys.argv[1]
names = []
rgx = re.compile(r"([0-9]+)")
for entry in os.listdir(sys.argv[1]):
    if not os.path.isfile(dir+"/"+entry):
        continue
    i = entry.rfind('.')
    if i < 0: 
        continue
    if entry[i:].lower() != '.cksub':
        continue
    name = entry[:i]
    result = rgx.findall(name)
    if len(result) != 1:
        continue
    if name == result[0]:   # 名称就是ID
        names.append(name)
    else:   # ID后面跟序号的要去掉序号
        try: os.rename(dir+"/"+name+".wav", dir+"/"+result[0]+".wav")
        except: {}

        try: os.rename(dir+"/"+entry, dir+"/"+result[0]+".cksub")
        except: {}
        names.append(result[0])

rgx = re.compile(r"([0-9]+)_.*")
for name in names:
    try:
        size = os.stat(dir+"/"+name+".wav").st_size
        num = 0
        for entry in os.listdir(sys.argv[1]):
            i = entry.rfind('.')
            if i < 0: 
                continue
            if entry[i:].lower() != '.wav':
                continue
            result = rgx.findall(entry[:i])
            if len(result) != 1:
                continue
            if result[0] != name:
                continue
            try:
                if abs(os.stat(dir+"/"+entry).st_size - size) < 20: # 文件一样大则认为两个文件一样(允许20字节误差)
                    os.remove(dir+"/"+entry)
                else:
                    os.rename(dir+"/"+entry, dir+"/"+name+f"_{num}.wav")
                    num += 1
            except:
                continue
    except:
        continue