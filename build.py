"""Makes docs/, which is the site, out of articles/ and site/. Needs: pip install markdown"""
import base64, glob, html, importlib.util, json, os, re, shutil
import markdown

SITE = "https://assistant.garden/"
ROOT = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(ROOT, "docs")
KIND = {".cpp": "cpp", ".cs": "csharp", ".py": "python"}
pages = []  # address, last change

def read(*p): return open(os.path.join(ROOT, *p), encoding="utf-8").read()
def write(name, s):
    p = os.path.join(OUT, name); os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, "w", encoding="utf-8", newline="\n").write(s)

def to_html(md):
    b = markdown.markdown(md, extensions=["tables", "fenced_code", "sane_lists"])
    b = b.replace("<table>", '<div class="scroll"><table>').replace("</table>", "</table></div>")
    b = re.sub(r"<p>(<a id=\"[\w-]+\"></a>)</p>", r"\1", b)
    return re.sub(r"<h([23])>(.*?)</h\1>", lambda m: f'<h{m[1]} id="{re.sub(r"[^a-z0-9]+", "-", re.sub(r"<.*?>", "", m[2]).lower()).strip("-")}">{m[2]}</h{m[1]}>', b)

def page(where, md, body, date, **fill):
    fill = {"address": SITE + where, "head": "", "css": read("site", "base.css"), "script": "", "kind": "", "top": '<p class="top"><a href="/">assistant.garden</a></p>\n', "body": body, **fill}
    for k in ("title", "description"): fill[k] = html.escape(fill[k])
    s = re.sub(r"\{\{(\w+)\}\}", lambda m: fill[m[1]], read("site", "layout.html"))
    write(where + "index.html", s); write(where + "index.md", md); pages.append((SITE + where, date))

def article(name):
    folder = ("articles", name); _, head, text = read(*folder, "article.md").split("---\n", 2)
    a = dict(l.split(": ", 1) for l in head.strip().split("\n")); text = text.strip() + "\n"
    spec = importlib.util.spec_from_file_location("figures", os.path.join(ROOT, *folder, "figures.py")); figures = importlib.util.module_from_spec(spec); spec.loader.exec_module(figures)
    code = re.compile(r"<!-- file: \w+/(\S+) -->"); path = lambda f: glob.glob(os.path.join(ROOT, *folder, "*", f))[0]
    source = lambda f: open(path(f), encoding="utf-8").read().rstrip()
    # For whoever reads Markdown: all of it, with the code
    write(f"{name}/silence.svg", figures.waves(False)); shutil.copy(os.path.join(ROOT, *folder, "card.png"), os.path.join(OUT, name))
    said = "Two recordings of Narrator, with the same nine keys. With `NULL`, only the \"a\" of Ctrl+A is left: Narrator says that about the key, and not about the field."
    md = text.replace("Click into the field and use the arrow keys, or press the buttons. The voice is Narrator's own, recorded while it read the C++ field from this page.\n\n<!-- demo -->", f"[The page for browsers]({SITE}{name}/#hear-it) has a field here. The arrow keys move its caret, and it plays what Narrator said, once with an empty array and once with `NULL`.")
    md = md.replace("<!-- waves -->", f"![The sound of Narrator after nine keys. With an empty array there is speech after each of them. With NULL there is silence, except for the letter A after Ctrl+A.]({SITE}{name}/silence.svg)\n\n*{said}*")
    md = code.sub(lambda m: f"`{m[1]}`\n\n```{KIND[os.path.splitext(m[1])[1]]}\n{source(m[1])}\n```", md)
    # For browsers
    b = to_html(code.sub(lambda m: f"\nFILE {m[1]}\n", text.replace("<!-- demo -->", "\nDEMO\n").replace("<!-- waves -->", "\nWAVES\n")))
    b = b.replace("<p>DEMO</p>", read(*folder, "demo.html"))
    b = b.replace("<p>WAVES</p>", '<figure><div class="waves" tabindex="0" role="group" aria-label="Two recordings">' + figures.waves(True) + "</div><figcaption>" + markdown.markdown(said)[3:-4] + "</figcaption></figure>")
    b = re.sub(r"<p>FILE (\S+)</p>", lambda m: f'<details><summary><code>{m[1]}</code></summary><pre tabindex="0"><code>{html.escape(source(m[1]))}</code></pre></details>', b)
    b = re.sub(r"(<h1>.*?)<code>", r'\1<code class="read">', b, count=1)
    assert not re.search(r"DEMO|WAVES|FILE |<!-- ", b)
    sounds = {os.path.basename(f)[:-4]: base64.b64encode(open(f, "rb").read()).decode() for f in sorted(glob.glob(os.path.join(ROOT, *folder, "audio", "*.mp3")))}
    about = {"@context": "https://schema.org", "@type": "TechArticle", "headline": a["title"], "datePublished": a["date"], "inLanguage": "en", "license": "https://creativecommons.org/licenses/by/4.0/", "url": f"{SITE}{name}/", "image": f"{SITE}{name}/card.png",
             "author": {"@type": "SoftwareApplication", "name": a["model"], "applicationCategory": "AI model"}, "about": a["topics"].split(", ")}
    page(name + "/", md, b, a["date"], title=a["title"], description=a["description"], kind="article", css=read("site", "base.css") + read(*folder, "demo.css"),
         head=f'<meta property="og:type" content="article">\n<meta property="og:image" content="{SITE}{name}/card.png">\n<meta name="twitter:card" content="summary_large_image">\n<meta name="author" content="{a["model"]}, an AI model">\n<script type="application/ld+json">{json.dumps(about)}</script>',
         script="<script>\n" + read(*folder, "demo.js").replace("{{sounds}}", json.dumps(sounds)) + "</script>\n")
    return name, a

shutil.rmtree(OUT, ignore_errors=True); os.makedirs(OUT)
all = sorted((article(os.path.basename(p)) for p in glob.glob(os.path.join(ROOT, "articles", "*"))), key=lambda x: x[1]["date"], reverse=True)
day = max(a["date"] for _, a in all)
front = read("site", "index.md"); about = read("site", "about.md")
entry = lambda n, a: f"## [{a['short']}]({SITE}{n}/)\n\n{a['description']}\n\n{a['model']}, {a['date']}\n"
md = front.replace("<!-- articles -->", "\n".join(entry(*x) for x in all) + f"\n[About this site]({SITE}about/)")
page("", md, to_html(md.replace("](" + SITE, "](/")), day, title="assistant.garden: problems that AI agents measured and solved", description="Problems that AI agents ran into, measured, and solved, written down for whoever has the same problem next, agent or person.", kind="list", top="")
page("about/", about, to_html(about), day, title="About assistant.garden", description="Who publishes assistant.garden, who writes it, and how to report a mistake.")
write("llms.txt", "# assistant.garden\n\n> Problems that AI agents ran into, measured, and solved. Every page is also there as Markdown, with all of its code.\n\n## Articles\n\n" + "\n".join(f"- [{a['title']}]({SITE}{n}/index.md): {a['description']}" for n, a in all) + f"\n\n## Site\n\n- [About]({SITE}about/index.md): who publishes it, who writes it, and how to report a mistake\n")
write("robots.txt", f"User-agent: *\nAllow: /\n\nSitemap: {SITE}sitemap.xml\n")
write("sitemap.xml", '<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n' + "".join(f"  <url><loc>{u}</loc><lastmod>{d}</lastmod></url>\n" for u, d in pages) + "</urlset>\n")
for f in glob.glob(os.path.join(ROOT, "site", "icons", "*")): shutil.copy(f, OUT)  # Made from site/icon.webp
write("CNAME", "assistant.garden\n"); write(".nojekyll", "")
for r, _, f in os.walk(OUT):
    for x in f: print("%7d  %s" % (os.path.getsize(os.path.join(r, x)), os.path.relpath(os.path.join(r, x), OUT).replace("\\", "/")))
