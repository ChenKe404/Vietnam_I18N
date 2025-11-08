import os
import sys
import xml.etree.ElementTree as ET

tree = ET.parse('./subtitle.xml')
root = tree.getroot()
for child in root:
    name = child.tag
    attr = child.attrib
    try:
        rate = attr['rate']
        total = attr['total']
    except:
        continue
    if len(rate) < 1 or len(total) < 1:
        continue 
    total = float(total)
    try:
        f = open('./subs/'+name+".cksub",'w')
    except:
        continue
    ranges = []
    for it in rate.split('|'):
        rg = it.split(':')
        if len(rg) < 2:
            continue
        s = float(rg[0])
        e = float(rg[1])
        if s == e or s > e:
            continue
        s = int(s / total * 1e8) / float(1e6)
        e = int(e / total * 1e8) / float(1e6)
        rg = [ s,e ]
        ranges.append(rg)

    items = []
    for item in child:
        if item.tag != 'Item':
            continue
        items.append(item.text)
    if len(ranges) < 1 or len(items) < 1:
        continue

    count = min(len(ranges), len(items))
    for i in range(count):
        rg = ranges[i]
        f.write("#\n")
        f.write(f"% {rg[0]} : {rg[1]}\n")
        f.write(f"> {items[i]}\n\n")
    f.close()
    a = 0