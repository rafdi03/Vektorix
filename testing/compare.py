#!/usr/bin/env python3
import csv, sys, math
from collections import defaultdict

def load(path):
    with open(path) as f:
        r=csv.reader(f)
        header=next(r)
        return header,list(r)

ref_h, ref = load(sys.argv[1])
act_h, act = load(sys.argv[2])

# Group by formula preserving order
ref_by = defaultdict(list)
for row in ref:
    ref_by[row[0]].append(row)
act_by = defaultdict(list)
for row in act:
    act_by[row[0]].append(row)

total=0; bad=0; max_rel=0.0; failures=[]
for name in ref_by:
    rlist=ref_by[name]; alist=act_by.get(name,[])
    for i,row in enumerate(rlist):
        if i>=len(alist):
            print("MISSING actual for",name); bad+=1; continue
        arow=alist[i]
        n=int(row[1])
        expected=float(row[2+n]); tol=float(row[2+n+1])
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