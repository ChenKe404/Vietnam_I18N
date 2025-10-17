import sys
import json

global inputs
global output
inputs = []
output = ""
is_input = False
is_output = False
for arg in sys.argv:
    if is_output:
        output = arg
        is_output = False
    elif arg == '-o':
        is_output = True
        is_input = False
    elif is_input:
        inputs.append(arg)
    elif arg == '-i':
        is_input = True
        is_output = False

if len(inputs) < 1 or output == '':
    exit(1)

strs = set()
for filename in inputs:
    try:
        with open(filename, 'r') as f:
            jo = json.load(f)
            for it in jo["strs"]:
                strs.add(it['v'])
    except:
        print(f'file "{filename}" not exists!')
        
trans = []
for str in strs:
    it = {
        'src' : str,
        'trs' : ''
    }
    trans.append(it)

data = {
    'default' : {
        'trans' : trans
    }
}

with open(output, 'w', encoding='utf-8') as f:
    json.dump(data, f, ensure_ascii=False, indent=2)
    print(f.name)