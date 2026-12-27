# Splits the framework text files at their "//@path/Class" lines into one .java file per class.
# Members written without public/private/protected are made public: the framework's packages
# reach into each other the way Android's own (hidden) internals do.
import sys,os,re
out=sys.argv[1]
AND="import java.util.*;import android.app.*;import android.content.*;import android.content.res.*;import android.graphics.*;import android.graphics.drawable.*;import android.os.*;import android.util.*;import android.view.*;import android.widget.*;import trios.*;import java.util.concurrent.Executor;import android.content.pm.*;import android.text.*;import android.animation.*;import android.view.animation.*;import java.lang.reflect.*;\n"
ACC={'public','private','protected'}
ANON=re.compile(r'new\s+[\w.$]+\s*(<[^(){};]*>)?\s*\((?:[^()]|\([^()]*\))*\)\s*$')
def publicize(s):
    o=[];i=0;n=len(s);stack=[];seg_start=0;enum_head=False
    def at_member(i):
        # i: index right after ; { } in a class body; returns text to insert
        j=i
        while j<n and s[j] in ' \t\r\n':j+=1
        while s.startswith('//',j):
            e=s.find('\n',j);j=n if e<0 else e
            while j<n and s[j] in ' \t\r\n':j+=1
        m=re.match(r'[A-Za-z_<]',s[j:j+1])
        if not m:return j,''
        w=re.match(r'\w+',s[j:]);w=w.group(0) if w else ''
        if w in ACC:return j,''
        w2=re.match(r'[\w$]+',s[j:]);w2=w2.group(0) if w2 else ''
        if stack and len(stack[-1])>1 and stack[-1][1]==w2 and re.match(r'[\w$]+\s*\(',s[j:]):return j,''
        if w=='static':
            k=j+6
            while k<n and s[k] in ' \t\r\n':k+=1
            if s[k:k+1]=='{':return j,''
        return j,'public '
    top=True
    while i<n:
        c=s[i]
        if s.startswith('//',i):
            e=s.find('\n',i);e=n if e<0 else e;o.append(s[i:e]);i=e;continue
        if s.startswith('/*',i):
            e=s.find('*/',i)+2;o.append(s[i:e]);i=e;continue
        if c in '"\'':
            j=i+1
            while j<n and s[j]!=c:j+=2 if s[j]=='\\' else 1
            o.append(s[i:j+1]);i=j+1;continue
        if c=='{':
            seg=s[seg_start:i];kind='block'
            if re.search(r'\b(class|interface|enum)\b',seg) and not re.search(r'[=(]',seg.split('class')[-1] if 'class' in seg else ''):kind='class'
            elif ANON.search(seg):kind='class'
            if kind=='class' and re.search(r'\benum\b',seg):kind='enum'
            en=re.search(r'\benum\s+([\w$]+)',seg)
            stack.append((kind,en.group(1)) if en else (kind,));o.append(c);i+=1;seg_start=i
            if kind=='class':
                j,ins=at_member(i);o.append(s[i:j]+ins);i=j;seg_start=i
            continue
        if c=='}':
            if stack:stack.pop()
            o.append(c);i+=1;seg_start=i
            if stack and stack[-1][0]=='class':
                j,ins=at_member(i);o.append(s[i:j]+ins);i=j;seg_start=i
            continue
        if c==';':
            o.append(c);i+=1;seg_start=i
            if stack and stack[-1][0]=='enum':stack[-1]=('class',)+stack[-1][1:]
            if stack and stack[-1][0]=='class':
                j,ins=at_member(i);o.append(s[i:j]+ins);i=j;seg_start=i
            continue
        o.append(c);i+=1
    return ''.join(o)
for f in sys.argv[2:]:
    cur=None;buf=[]
    def flush():
        if not cur:return
        pk=os.path.dirname(cur).replace('/','.');dst=os.path.join(out+('2' if '$' in cur else ''),cur+'.java');os.makedirs(os.path.dirname(dst),exist_ok=True)
        body="".join(buf).strip()
        hoist=''
        while body.startswith('import '):
            e=body.index(';')+1;hoist+=body[:e];body=body[e:].strip()
        if not re.match(r'(public|private|protected)\b',body):body='public '+body
        imp=("import java.util.*;import trios.*;\n" if pk.startswith('java') else AND)+hoist+"\n"
        body=re.sub(r'\bprotected\b','public',body)
        open(dst,'w').write("package %s;\n%s%s\n"%(pk,imp,publicize(body)))
    for line in open(f,encoding='utf-8'):
        if line.startswith('//@'):
            flush();cur=line[3:].strip();buf=[]
        elif cur:buf.append(line)
    flush()
