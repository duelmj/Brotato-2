"""Sets and measures how hard levels 2 to 5 are. Run from the project folder.
    set <health and damage of evil clankers for level 2, 3, 4 and 5: eight numbers>   writes them into Config/DefaultGame.ini
    queue <file> <seed> <games per map> [levels]   a list of expert games over all clankers and maps, for Playtest.py queue
    show <json>   wins by level and map, and the rounds where runs were lost"""
import re,sys,json,random,collections
ini='Config/DefaultGame.ini'; ids=['Loose','Rust','Meltdown','Total']
if sys.argv[1]=='set':
    s=open(ini,encoding='utf-8',newline='').read(); v=sys.argv[2:]
    for i,k in enumerate(ids):
        s,n=re.subn(r'(\+DifficultyLevels=\(Id="%s".*?EnemyHP=)[\d.]+(,EnemyDamage=)[\d.]+'%k,lambda m:m[1]+v[2*i]+m[2]+v[2*i+1],s); assert n==1,k
    open(ini,'w',encoding='utf-8',newline='').write(s)
elif sys.argv[1]=='queue':
    who=re.findall(r'^\+Characters=\(Id="(\w+)"',open(ini,encoding='utf-8').read(),re.M); R=random.Random(int(sys.argv[3])); L=[]
    for l in (sys.argv[5] if len(sys.argv)>5 else '2,3,4,5').split(','):
        pool=[]
        for m in ('Yard','Hellforge','Reactor'):
            for n in range(int(sys.argv[4])):
                if not pool: pool=who[:]; R.shuffle(pool)
                L.append(f"expert {pool.pop()} {l}@{m} top 1 expert {int(sys.argv[3])+n}")
    open(sys.argv[2],'w').write('\n'.join(L)); print(len(L),'games')
else:
    r=json.load(open(sys.argv[2]))
    for l in (1,2,3,4,5):
        m=[x for x in r if x['level']==l]
        if m: print(l,f"{sum(x['won'] for x in m)}/{len(m)} = {100*sum(x['won'] for x in m)/len(m):.0f}%",{k:f"{sum(x['won'] for x in m if x['map']==k)}/{sum(x['map']==k for x in m)}" for k in ('Yard','Hellforge','Reactor')},'lost in',dict(sorted(collections.Counter(x['round'] for x in m if not x['won']).items())))
