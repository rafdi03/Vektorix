#!/usr/bin/env python3
import csv, sys, math

def load(path):
    rows=[]
    with open(path) as f:
        r=csv.reader(f)
        header=next(r)
        for row in r:
            rows.append(row)
    return header,rows

ref_h, ref = load(sys.argv[1])
act_h, act = load(sys.argv[2])

# index reference by (formula, inputs tuple)
from collections import defaultdict
ref_map = defaultdict(list)
for row in ref:
    name=row[0]; n=int(row[1])
    ins=tuple(float(x) for x in row[2:2+n])
    ref_map[(name,ins)].append((float(row[2+5]), float(row[2+5+1])))  # expected, tol (cols: 2..6 inputs, 7 expected, 8 tol)

# build actual lookup
act_map = {}
for row in act:
    # formula,value,success,errorMsg
    pass

# Simpler: pair by order within same formula
import itertools
max_rel=0.0; failures=[]
ri=0; ai=0
# group both by formula preserving order
ref_by_formula=defaultdict(list)
for row in ref:
    ref_by_formula[row[0]].append(row)
act_by_formula=defaultdict(list)
for row in act:
    act_by_formula[row[0]].append(row)

total=0; bad=0
for name in ref_by_formula:
    rlist=ref_by_formula[name]; alist=act_by_formula.get(name,[])
    for i,row in enumerate(rlist):
        if i>=len(alist): 
            print("MISSING actual for",name); bad+=1; continue
        arow=alist[i]
        expected=float(row[7]); tol=float(row[8])
        actual=float(arow[1]); succ=arow[2]=="1"
        total+=1
        if not succ:
            bad+=1
            if len(failures)<20: failures.append((name,"FAIL",expected,actual,arow[3]))
            continue
        if abs(expected)<1e-15:
            rel=abs(expected-actual)
        else:
            rel=abs((expected-actual)/expected)
        if rel>max_rel: max_rel=rel
        if rel>tol:
            bad+=1
            if len(failures)<20: failures.append((name,"TOL",expected,actual,rel))

print(f"Total compared: {total}")
print(f"Max relative error: {max_rel:.3e}")
print(f"Failures: {bad}/{total}")
for f in failures:
    print(f)
PY