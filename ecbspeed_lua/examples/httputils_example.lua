-- Exemple : module httputils (URL, requetes, HTML, extraction de balises)

-- URL
local enc = httputils.encodeURL("cafe & creme/ete?")
print("encodeURL :", enc)
print("decodeURL :", httputils.decodeURL(enc))
print("form      :", httputils.decodeFormURL("a+b%21"))     -- "a b!"

-- Query string
local q = httputils.parseQuery("name=Zoe+Dupont&age=30&city=Li%C3%A8ge")
print("parseQuery:", q.name, q.age, q.city)
print("buildQuery:", httputils.buildQuery({ x = "1 2", y = "a&b" }))

-- HTML
local esc = httputils.escapeHtml('<b class="x">Tom & Jerry</b>')
print("escape    :", esc)
print("unescape  :", httputils.unescapeHtml(esc))

-- Extraction
local html = [[
<ul>
  <li><a href="/one">Un</a></li>
  <li><a href="/two">Deux</a></li>
</ul>]]

local idx, item = 1, nil
repeat
  item, idx = httputils.extractTag(html, "li", idx)
  if item then print("<li> :", item) end
until not item

idx = 1
local href
repeat
  href, idx = httputils.extractAttr(html, "a", "href", idx)
  if href then print("href :", href) end
until not href or not idx

-- En-tetes HTTP
local h = httputils.parseHeaders("Content-Type: text/html\r\nContent-Length: 42\r\n")
print("headers   :", h["content-type"], h["content-length"])  -- noms en minuscules
