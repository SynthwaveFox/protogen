import pcbnew, sys, math
b=pcbnew.LoadBoard(sys.argv[1]); pcbnew.ZONE_FILLER(b).Fill(b.Zones())
mm=pcbnew.FromMM; CU=[pcbnew.F_Cu,pcbnew.B_Cu]
items=[]
for f in b.GetFootprints():
    for p in f.Pads(): items.append((p,f"{f.GetReference()}.{p.GetNumber()}"))
for t in b.GetTracks(): items.append((t,"via" if isinstance(t,pcbnew.PCB_VIA) else "trk"))
viol=0; minc=99
for L in CU:
    sh=[(o,l,o.GetEffectiveShape(L),o.GetNetCode()) for o,l in items if o.IsOnLayer(L)]
    for i in range(len(sh)):
        for j in range(i+1,len(sh)):
            a,b2=sh[i],sh[j]
            if a[3]==b2[3] and a[3]!=0: continue
            if a[0].GetParent()==b2[0].GetParent() and isinstance(a[0],pcbnew.PAD) and a[3]==0: continue
            if a[2].Collide(b2[2],mm(0.2)):
                # actual distance
                viol+=1; print("CLEAR",pcbnew.LayerName(L) if hasattr(pcbnew,'LayerName') else L,a[1],a[0].GetNetname(),b2[1],b2[0].GetNetname(),pcbnew.ToMM(a[0].GetPosition().x),pcbnew.ToMM(a[0].GetPosition().y))
    # zones vs other nets
    for z in b.Zones():
        if z.GetIsRuleArea() or not z.IsOnLayer(L): continue
        fp=z.GetFilledPolysList(L)
        for o,l,s,n in sh:
            if n!=z.GetNetCode() and fp.Collide(s,mm(0.2)):
                viol+=1; print("ZONE",l,o.GetNetname())
# holes (NPTH and drills) vs copper of other nets
for f in b.GetFootprints():
    for p in f.Pads():
        if p.GetDrillSize().x==0: continue
        hr=p.GetDrillSize().x/2
        for o,l in items:
            if o is p or (o.GetNetCode()==p.GetNetCode() and p.GetNetCode()!=0): continue
            for L in CU:
                if o.IsOnLayer(L):
                    hole=pcbnew.SHAPE_CIRCLE(p.GetPosition(),int(hr))
                    if o.GetEffectiveShape(L).Collide(hole,mm(0.25)) and not (isinstance(o,pcbnew.PAD) and o.GetParent()==p.GetParent()):
                        viol+=1; print("HOLE",f.GetReference(),l,o.GetNetname()); break
# edge
bb=b.GetBoardEdgesBoundingBox()
for o,l in items:
    for L in CU:
        if o.IsOnLayer(L):
            r=o.GetEffectiveShape(L).BBox()
            d=min(r.GetLeft()-bb.GetLeft(),r.GetTop()-bb.GetTop(),bb.GetRight()-r.GetRight(),bb.GetBottom()-r.GetBottom())
            minc=min(minc,pcbnew.ToMM(d))
print("violations",viol,"closest copper to edge",round(minc,2))
