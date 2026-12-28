# the data set's own meshes -> triangles with a label (1 folds, 2 walls, 3 lips), as numpy
import zipfile,sys,numpy as np
z=zipfile.ZipFile(sys.argv[1]); names={i.filename.split('/')[-1]:i for i in z.infolist()}
for w in sys.argv[2:]:
    L=z.read(names[w+'-fem.msh']).decode('latin1').split('\n'); k=L.index(next(x for x in L if x.strip()=='$Nodes')); n=int(L[k+1])
    a=np.array([x.split() for x in L[k+2:k+2+n]],float); no=np.zeros((int(a[:,0].max())+1,3)); no[a[:,0].astype(int)]=a[:,1:4]
    k=L.index(next(x for x in L if x.strip()=='$Elements')); n=int(L[k+1]); T=[];G=[]
    for x in L[k+2:k+2+n]:
        q=x.split()
        if q[1]=='2': T.append([int(v) for v in q[-3:]]); G.append(int(q[3]))
    np.savez_compressed(w+'.npz',tri=no[np.array(T)],label=np.array(G)); print(w,len(T))
