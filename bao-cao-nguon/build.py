import re,subprocess,sys,html
from pypdf import PdfReader
CH="/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
body=open("body_f.html",encoding="utf8").read()
heads=[]
def num(m):
    i=len(heads); heads.append((m[1],re.sub("<.*?>","",m[2]))); return f'<h{m[1]} id="h{i}">{m[2]}</h{m[1]}>'
body=re.sub(r"<h([12])>(.*?)</h\1>",num,body)
def make(pages):
    toc="".join(f'<div class="l{l}"><span>{t}</span><i></i><span>{p}</span></div>' for (l,t),p in zip(heads,pages))
    open("out.html","w",encoding="utf8").write('<!doctype html><html lang="vi"><meta charset="utf8"><title>Báo cáo đồ án: Robot trợ lý trên ô tô dùng ESP32</title><link rel="stylesheet" href="report.css">'+body.replace("@@TOC@@",toc)+"</html>")
    subprocess.run([CH,"--headless=new","--user-data-dir=prof","--no-pdf-header-footer","--print-to-pdf=out.pdf","--virtual-time-budget=5000","out.html"],check=True,capture_output=True)
make(["0"]*len(heads))
norm=lambda s:re.sub(r"\s+","",html.unescape(s)).lower()
txt=[norm(p.extract_text()) for p in PdfReader("out.pdf").pages]
start=next(i for i,t in enumerate(txt) if "mụclục" in t)
pages=[];cur=start+1
for l,t in heads:
    cur=next((i for i in range(cur,len(txt)) if norm(t) in txt[i]),None)
    assert cur is not None,t
    pages.append(str(cur+1))
make(pages); print(len(txt),"trang"); print(list(zip([h[1] for h in heads],pages)))
