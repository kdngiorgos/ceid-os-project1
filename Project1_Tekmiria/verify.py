from pathlib import Path
import re, subprocess, collections
p=Path(__file__).parent
ev=p/'evidence'
lines=[]
for m,n in [(3,8),(1,4),(5,2)]:
    s=(ev/f'station_{m}_{n}.log').read_text()
    arrivals={int(i):int(pid) for i,pid in re.findall(r'Όχημα\s+(\d+) \(pid (\d+)\):',s)}
    waiting=re.findall(r'Όχημα\s+(\d+): όλες',s)
    active={}; done=set(); peak=0; last=0
    assert len(arrivals)==n and len(set(arrivals.values()))==n
    for line in s.splitlines():
        if '| θύρες [' not in line: continue
        i=int(re.search(r'Όχημα\s+(\d+):',line)[1]); k=int(re.search(r'θύρα (\d+)',line)[1])
        assert 0<=k<m
        if 'ξεκινά' in line:
            assert k not in active and i not in active.values() and i not in done
            active[k]=i
        else:
            assert active.pop(k)==i
            done.add(i)
        bits,ac,tc=re.search(r'θύρες \[([01 ]+)\] ενεργά (\d+) φορτίσεις (\d+)',line).groups()
        bits=[int(x) for x in bits.split()]; ac=int(ac);tc=int(tc)
        assert len(bits)==m and sum(bits)==ac==len(active) and ac<=m and tc==len(done)
        assert [idx for idx,x in enumerate(bits) if x]==sorted(active)
        peak=max(peak,ac)
    assert not active and len(done)==n and f'Οχήματα: {n}, ολοκληρωμένες φορτίσεις: {n}, ενεργά οχήματα: 0' in s
    lines.append(f'M={m}, N={n}: arrivals={len(arrivals)}, wait messages={len(waiting)}, peak={peak}, completed={len(done)}, active=0, all invariants PASS')
for args in [('0','3'),('65','1'),('2','0'),('2x','5'),('2',)]:
    r=subprocess.run(['./charging_station',*args],cwd=p/'2_semaphores',capture_output=True,text=True)
    assert r.returncode==1
    lines.append(f'$ ./charging_station {" ".join(args)}\n{r.stderr.strip()}\nexit={r.returncode}')
(ev/'station_checks.txt').write_text('\n'.join(lines)+'\n')
print('\n'.join(lines))

# Independent discrete simulation: boundary arrivals added before requeue.
P={1:(0,24,3),2:(4,12,1),3:(8,18,2),4:(14,8,1),5:(20,15,4),6:(26,6,2)}
def simulate(rr):
    r={k:v[1] for k,v in P.items()}; q=collections.deque(); t=0; timeline=[]; completed={}; cur=None; used=0
    while r and len(completed)<6:
        for i,(a,b,prio) in P.items():
            if a==t:q.append(i)
        if rr:
            if cur is not None and (r[cur]==0 or used==8):
                if r[cur]:q.append(cur)
                cur=None;used=0
            if cur is None:cur=q.popleft()
        else:
            if cur is not None and r[cur]==0:cur=None
            candidate=min(q,key=lambda i:(P[i][2],P[i][0])) if q else None
            if candidate is not None and (cur is None or P[candidate][2]<P[cur][2]):
                if cur is not None:q.append(cur)
                q.remove(candidate);cur=candidate
        r[cur]-=1;used+=1;timeline.append(cur);t+=1
        if r[cur]==0:completed[cur]=t
    segments=[]
    for t,i in enumerate(timeline):
        if not segments or segments[-1][2]!=i:segments.append([t,t+1,i])
        else:segments[-1][1]=t+1
    vals=[(i,completed[i],completed[i]-P[i][0],completed[i]-P[i][0]-P[i][1]) for i in P]
    assert sum(v[2]-v[3] for v in vals)==83
    return segments, vals
results=[]
for rr in [True,False]:
    seg,v=simulate(rr)
    results.append(f'{"RR q=8" if rr else "Preemptive priority"}\n'+str(seg)+'\n'+str(v)+f'\nMean TAT={sum(t[2] for t in v)/6:.4f}, WT={sum(t[3] for t in v)/6:.4f}')
(ev/'schedule_checks.txt').write_text('\n\n'.join(results)+'\n')
print('\n\n'.join(results))
