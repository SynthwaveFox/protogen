import pcbnew, sys
from collections import defaultdict
b=pcbnew.LoadBoard(sys.argv[1] if len(sys.argv)>1 else "WiringHub.kicad_pcb")
pcbnew.ZONE_FILLER(b).Fill(b.Zones()); b.BuildConnectivity()
print("kicad unconnected:", b.GetConnectivity().GetUnconnectedCount(True))
CU=[pcbnew.F_Cu,pcbnew.B_Cu]
nodes=[]  # (net, {layer:shape}, label)
for f in b.GetFootprints():
    for p in f.Pads():
        if p.GetNetCode()>0: nodes.append((p.GetNetCode(),{L:p.GetEffectiveShape(L) for L in CU if p.IsOnLayer(L)},f"{f.GetReference()}.{p.GetNumber()}"))
for t in b.GetTracks():
    if t.GetNetCode()>0: nodes.append((t.GetNetCode(),{L:t.GetEffectiveShape(L) for L in CU if t.IsOnLayer(L)},None))
for z in b.Zones():
    if z.GetIsRuleArea(): continue
    for L in CU:
        if not z.IsOnLayer(L): continue
        fp=z.GetFilledPolysList(L)
        for k in range(fp.OutlineCount()):
            isl=pcbnew.SHAPE_POLY_SET(); isl.AddOutline(fp.Outline(k))
            for h in range(fp.HoleCount(k)): isl.AddHole(fp.Hole(k,h))
            nodes.append((z.GetNetCode(),{L:isl},f"zone-island"))
par=list(range(len(nodes)))
def find(i):
    while par[i]!=i: par[i]=par[par[i]]; i=par[i]
    return i
bynet=defaultdict(list)
for i,n in enumerate(nodes): bynet[n[0]].append(i)
for n,ids in bynet.items():
    for a in range(len(ids)):
        for c in range(a+1,len(ids)):
            i,j=ids[a],ids[c]
            if find(i)==find(j): continue
            si,sj=nodes[i][1],nodes[j][1]
            for L in set(si)&set(sj):
                A,B=si[L],sj[L]
                if isinstance(A,pcbnew.SHAPE_POLY_SET) and isinstance(B,pcbnew.SHAPE_POLY_SET): continue
                if isinstance(B,pcbnew.SHAPE_POLY_SET): A,B=B,A
                if A.Collide(B,0): par[find(i)]=find(j); break
bad=0
for n,ids in bynet.items():
    groups=defaultdict(list)
    for i in ids:
        if nodes[i][2] and nodes[i][2]!="zone-island": groups[find(i)].append(nodes[i][2])
    if len(groups)>1:
        bad+=1; print(b.GetNetInfo().GetNetItem(n).GetNetname(), sorted(groups.values(),key=len)[:-1], "...main group", len(max(groups.values(),key=len)))
print("nets split:",bad)
