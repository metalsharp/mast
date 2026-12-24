// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/ole/xml.cpp: MSXML's documents: reading, the tree, changing it, writing, XPath and XSL patterns.
#include "check.h"
#include <msxml6.h>

struct Text {       // a BSTR that goes by itself
    BSTR b = NULL;
    Text() {}
    Text(const wchar_t *t) : b(SysAllocString(t)) {}
    ~Text() { SysFreeString(b); }
    operator BSTR() { return b; }
    BSTR *operator&() { SysFreeString(b); b = NULL; return &b; }
};
struct Value : VARIANT {
    Value() { VariantInit(this); }
    Value(const wchar_t *t) { VariantInit(this); vt = VT_BSTR; bstrVal = SysAllocString(t); }
    Value(long n) { VariantInit(this); vt = VT_I4; lVal = n; }
    Value(IUnknown *p) { VariantInit(this); vt = VT_UNKNOWN; punkVal = p; if (p) p->AddRef(); }
    ~Value() { VariantClear(this); }
};
template <class T> struct Ref {
    T *p = NULL;
    ~Ref() { if (p) p->Release(); }
    T *operator->() { return p; }
    operator T *() { return p; }
    T **operator&() { if (p) p->Release(); p = NULL; return &p; }
};
using Doc = Ref<IXMLDOMDocument2>; using Node = Ref<IXMLDOMNode>; using List = Ref<IXMLDOMNodeList>;
DEFINE_GUID(CLASS_3, 0xf5078f32, 0xc551, 0x11d3, 0x89, 0xb9, 0, 0, 0xf8, 0x1f, 0xe2, 0x21);
DEFINE_GUID(CLASS_6, 0x88d96a05, 0xf192, 0x11d4, 0xa6, 0x5f, 0, 0x40, 0x96, 0x32, 0x51, 0xe5);
DEFINE_GUID(CLASS_PLAIN, 0xf6d90f11, 0x9c73, 0x11d3, 0xb3, 0x2e, 0, 0xc0, 0x4f, 0x99, 0x0b, 0xb4);
DEFINE_GUID(CLASS_OLD, 0x2933bf90, 0x7b36, 0x11d2, 0xb2, 0x0e, 0, 0xc0, 0x4f, 0x98, 0x3e, 0x60);

static bool make(Doc &d, REFCLSID c = CLASS_6) {
    HRESULT r = CoCreateInstance(c, NULL, CLSCTX_INPROC_SERVER, __uuidof(IXMLDOMDocument2), (void **)&d);
    IS(r, S_OK); return d.p != NULL;
}
static bool read(Doc &d, const wchar_t *t, REFCLSID c = CLASS_6) {
    if (!make(d, c)) return false;
    VARIANT_BOOL yes = 5; Text b(t); IS(d->loadXML(b, &yes), S_OK); IS(yes, VARIANT_TRUE); return yes == VARIANT_TRUE;
}
#define XML_IS(node, v) do { Text t_; OK((node)->get_xml(&t_)); TEXT_IS(t_.b, v); } while (0)
// What a query finds, each node's name and text, or "error" or "none".
static std::wstring find(IXMLDOMNode *n, const wchar_t *q) {
    List l; Text b(q); HRESULT r = n->selectNodes(b, &l); if (FAILED(r)) return L"error";
    std::wstring s; long count = -1; l->get_length(&count); long seen = 0;
    for (;;) { Node c; if (l->nextNode(&c) != S_OK) break; Text name, text; c->get_nodeName(&name); c->get_text(&text); s += (seen++ ? L" " : L"") + std::wstring(name.b) + L"=" + text.b; }
    if (seen != count) return L"counts differ";
    return seen ? s : L"none";
}
#define FINDS(n, q, v) do { std::wstring w_ = find(n, q); TEXT_IS(w_.c_str(), v); } while (0)

static void classes() {
    struct { const wchar_t *name; const GUID *c; } all[] = { { L"Msxml2.DOMDocument", &CLASS_PLAIN }, { L"Msxml2.DOMDocument.3.0", &CLASS_3 }, { L"Msxml2.DOMDocument.6.0", &CLASS_6 }, { L"MSXML.DOMDocument", &CLASS_OLD }, { L"Microsoft.XMLDOM", &CLASS_OLD } };
    for (auto &a : all) {
        CLSID c = {}; IS(CLSIDFromProgID(a.name, &c), S_OK); CHECK(c == *a.c);
        Ref<IXMLDOMDocument> d; IS(CoCreateInstance(c, NULL, CLSCTX_INPROC_SERVER, __uuidof(IXMLDOMDocument), (void **)&d), S_OK); if (!d.p) continue;
        Ref<IDispatch> i; IS(d->QueryInterface(IID_IDispatch, (void **)&i), S_OK); Node n; IS(d->QueryInterface(__uuidof(IXMLDOMNode), (void **)&n), S_OK);
        Ref<IXMLDOMElement> e; IS(d->QueryInterface(__uuidof(IXMLDOMElement), (void **)&e), E_NOINTERFACE);
        VARIANT_BOOL b = 0; IS(d->get_async(&b), S_OK); IS(b, VARIANT_TRUE); IS(d->put_async(VARIANT_FALSE), S_OK); IS(d->get_async(&b), S_OK); IS(b, VARIANT_FALSE);
        long state = 0; IS(d->get_readyState(&state), S_OK); IS(state, 4);
        Ref<IXMLDOMElement> top; IS(d->get_documentElement(&top), S_FALSE); CHECK(!top.p);
    }
    Doc d; if (!make(d)) return;
    Value v; Text l(L"SelectionLanguage"); IS(d->getProperty(l, &v), S_OK); IS(v.vt, VT_BSTR); TEXT_IS(v.bstrVal, L"XPath");
    Doc e; if (!make(e, CLASS_3)) return; Value w; IS(e->getProperty(l, &w), S_OK); TEXT_IS(w.bstrVal, L"XSLPattern"); Text bad(L"Nothing"); IS(e->setProperty(bad, w), E_FAIL);
}
static const wchar_t SHOP[] = L"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\r\n<!-- list --><shop owner='A &amp; B' xml:lang=\"en-US\">\n <item id=\"1\" price=\"2.5\">Tea</item>\n <item id=\"2\" price=\"10\">Milk &lt;1&#x31;&gt;</item>\n"
    L" <box><item id=\"3\" price=\"4\"><![CDATA[a<b]]></item><empty/></box>\n</shop>";
static void reading() {
    Doc d; if (!read(d, SHOP)) return;
    Ref<IXMLDOMElement> top; IS(d->get_documentElement(&top), S_OK); if (!top.p) return;
    Text name; IS(top->get_tagName(&name), S_OK); TEXT_IS(name.b, L"shop"); DOMNodeType kind; IS(top->get_nodeType(&kind), S_OK); IS(kind, NODE_ELEMENT);
    Value v; Text owner(L"owner"), none(L"none"); IS(top->getAttribute(owner, &v), S_OK); TEXT_IS(v.bstrVal, L"A & B"); Value n; IS(top->getAttribute(none, &n), S_FALSE); IS(n.vt, VT_NULL);
    // The spaces between tags aren't kept.
    List kids; IS(top->get_childNodes(&kids), S_OK); long count = 0; IS(kids->get_length(&count), S_OK); IS(count, 3);
    Node second; IS(kids->get_item(1, &second), S_OK); Text t; IS(second->get_text(&t), S_OK); TEXT_IS(t.b, L"Milk <11>"); XML_IS(second, L"<item id=\"2\" price=\"10\">Milk &lt;11&gt;</item>");
    Node first; IS(kids->get_item(0, &first), S_OK); Node again; IS(second->get_previousSibling(&again), S_OK); CHECK(first.p == again.p); Node before; IS(first->get_previousSibling(&before), S_FALSE); CHECK(!before.p);
    Node past; IS(kids->get_item(3, &past), S_FALSE); IS(kids->get_item(-1, &past), S_FALSE); Node parent; IS(first->get_parentNode(&parent), S_OK); CHECK(parent.p == (IXMLDOMNode *)top.p);
    Ref<IXMLDOMNamedNodeMap> map; IS(first->get_attributes(&map), S_OK); IS(map->get_length(&count), S_OK); IS(count, 2); Text price(L"price"); Node a; IS(map->getNamedItem(price, &a), S_OK); Value p; IS(a->get_nodeValue(&p), S_OK); TEXT_IS(p.bstrVal, L"2.5");
    IS(a->get_nodeType(&kind), S_OK); IS(kind, NODE_ATTRIBUTE); XML_IS(a, L"price=\"2.5\""); IS(map->getNamedItem(none, &a), S_FALSE); CHECK(!a.p);
    Ref<IUnknown> u; IS(kids->_newEnum(&u), S_OK); Ref<IEnumVARIANT> each; IS(u->QueryInterface(IID_IEnumVARIANT, (void **)&each), S_OK); VARIANT vs[5]; ULONG got = 0; IS(each->Next(5, vs, &got), S_FALSE); IS(got, 3);
    for (ULONG i = 0; i < got; i++) { IS(vs[i].vt, VT_DISPATCH); VariantClear(&vs[i]); }
    // The declaration, the comment and the element.
    List all; IS(d->get_childNodes(&all), S_OK); IS(all->get_length(&count), S_OK); IS(count, 3); Node decl; IS(all->get_item(0, &decl), S_OK); IS(decl->get_nodeType(&kind), S_OK); IS(kind, NODE_PROCESSING_INSTRUCTION);
    Doc whole; if (read(whole, L"<a><b/>\n</a>")) XML_IS(whole, L"<a><b/></a>\r\n");
    Doc keep; if (make(keep)) { IS(keep->put_preserveWhiteSpace(VARIANT_TRUE), S_OK); VARIANT_BOOL yes; Text x(L"<a> <b/>\n</a>"); IS(keep->loadXML(x, &yes), S_OK); XML_IS(keep, L"<a> <b/>\r\n</a>\r\n"); }
    Doc spaces; if (read(spaces, L"<p:a xmlns:p='u:1' xmlns='u:2'><b p:c='1'/></p:a>")) {
        Ref<IXMLDOMElement> e; spaces->get_documentElement(&e); Text x, y, z; IS(e->get_namespaceURI(&x), S_OK); TEXT_IS(x.b, L"u:1"); IS(e->get_prefix(&y), S_OK); TEXT_IS(y.b, L"p"); IS(e->get_baseName(&z), S_OK); TEXT_IS(z.b, L"a");
        Node b; IS(e->get_firstChild(&b), S_OK); IS(b->get_namespaceURI(&x), S_OK); TEXT_IS(x.b, L"u:2"); IS(b->get_prefix(&y), S_FALSE); CHECK(!y.b);
    }
}
static void errors() {
    struct { const wchar_t *x; long code, line, place; } bad[] = {
        { L"", (long)0xC00CE558, 1, 1 }, { L"<a>", (long)0xC00CE553, 1, 4 }, { L"<a>\n</b>", (long)0xC00CE56D, 2, 3 }, { L"<a/><b/>", (long)0xC00CE555, 1, 5 }, { L"x", (long)0xC00CE556, 1, 1 },
        { L"<a>&none;</a>", (long)0xC00CE50D, 1, 4 }, { L"<a b='1' b='2'/>", (long)0xC00CE50E, 1, 10 }, { L"<!DOCTYPE a><a/>", (long)0xC00CE584, 1, 2 },
    };
    Doc d; if (!make(d)) return;
    for (auto &b : bad) {
        VARIANT_BOOL yes = 5; Text x(b.x); IS(d->loadXML(x, &yes), S_FALSE); IS(yes, VARIANT_FALSE); Ref<IXMLDOMParseError> e; IS(d->get_parseError(&e), S_OK); if (!e.p) continue;
        long v = 0; IS(e->get_errorCode(&v), S_OK); IS(v, b.code); IS(e->get_line(&v), S_OK); IS(v, b.line); IS(e->get_linepos(&v), S_OK); IS(v, b.place); Text why; IS(e->get_reason(&why), S_OK); CHECK(why.b && wcslen(why.b) > 5);
    }
    VARIANT_BOOL yes = 5; Text good(L"<a/>"); IS(d->loadXML(good, &yes), S_OK); Ref<IXMLDOMParseError> e; IS(d->get_parseError(&e), S_OK); long v = 5; IS(e->get_errorCode(&v), S_FALSE); IS(v, 0);
    Value gone(L"C:\\not\\there.xml"); IS(d->load(gone, &yes), S_FALSE); IS(yes, VARIANT_FALSE); IS(e->get_errorCode(&v), S_OK); IS(v, (long)0x800C0006);
    Doc old; if (read(old, L"<!DOCTYPE a [<!ELEMENT a ANY> <!-- ]> -->]><a/>", CLASS_3)) { Ref<IXMLDOMDocumentType> t; IS(old->get_doctype(&t), S_OK); Text n; if (t.p) { IS(t->get_name(&n), S_OK); TEXT_IS(n.b, L"a"); } }
    // A document's own entities, in texts and values, and in each other; the first of a name counts. One that is made of itself has no end.
    Doc own; if (read(own, L"<!DOCTYPE a [<!-- <!ENTITY e 'no'> --><!ENTITY e \"an &#x20AC; &f;\"><!ENTITY f 'inner &amp; one'><!ENTITY e 'late'>]><a b='&f;'>1 &e; 2</a>", CLASS_3)) {
        Ref<IXMLDOMElement> e; own->get_documentElement(&e); Text x, b(L"b"); IS(e->get_text(&x), S_OK); TEXT_IS(x.b, L"1 an \x20AC inner & one 2"); Value v; IS(e->getAttribute(b, &v), S_OK); if (v.vt == VT_BSTR) TEXT_IS(v.bstrVal, L"inner & one");
    }
    Doc endless; if (make(endless, CLASS_3)) { VARIANT_BOOL got = 5; Text x(L"<!DOCTYPE a [<!ENTITY r '&r;'>]><a>&r;</a>"); IS(endless->loadXML(x, &got), S_FALSE); }
}
static void changing() {
    Doc d; if (!make(d)) return;
    Text target(L"xml"), version(L"version=\"1.0\""), list(L"list"), one(L"one"), space(L"urn:x"), pn(L"p:n");
    Ref<IXMLDOMProcessingInstruction> pi; IS(d->createProcessingInstruction(target, version, &pi), S_OK); Node put; IS(d->appendChild(pi, &put), S_OK); CHECK(put.p == (IXMLDOMNode *)pi.p);
    Ref<IXMLDOMElement> top, a; IS(d->createElement(list, &top), S_OK); IS(d->appendChild(top, NULL), S_OK); IS(d->createElement(one, &a), S_OK); IS(top->appendChild(a, NULL), S_OK);
    Value seven(7L); Text n(L"n"), q(L"q"); IS(a->setAttribute(n, seven), S_OK); Value quoted(L"\"<&\n"); IS(a->setAttribute(q, quoted), S_OK); Text body(L"x < y"); IS(a->put_text(body), S_OK);
    Value kind(1L); Node ns; IS(d->createNode(kind, pn, space, &ns), S_OK); Value at(a.p); IS(top->insertBefore(ns, at, NULL), S_OK);
    XML_IS(d, L"<?xml version=\"1.0\"?>\r\n<list><p:n xmlns:p=\"urn:x\"/><one n=\"7\" q=\"&quot;&lt;&amp;&#10;\">x &lt; y</one></list>\r\n");
    // Not in itself, not twice at the top, and no text there.
    IS(a->appendChild(top, NULL), E_FAIL); Ref<IXMLDOMElement> more; d->createElement(one, &more); IS(d->appendChild(more, NULL), E_FAIL); Ref<IXMLDOMText> t; Text words(L"hello"); IS(d->createTextNode(words, &t), S_OK); IS(d->appendChild(t, NULL), E_FAIL);
    Ref<IXMLDOMDocumentFragment> f; IS(d->createDocumentFragment(&f), S_OK); IS(f->appendChild(more, NULL), S_OK); IS(f->appendChild(t, NULL), S_OK); Node was; IS(top->replaceChild(f, a, &was), S_OK); CHECK(was.p == (IXMLDOMNode *)a.p);
    XML_IS(top, L"<list><p:n xmlns:p=\"urn:x\"/><one/>hello</list>"); Text sub; IS(t->substringData(1, 3, &sub), S_OK); TEXT_IS(sub.b, L"ell"); Text ins(L"--"); IS(t->insertData(2, ins), S_OK); IS(t->deleteData(0, 1), S_OK); IS(t->replaceData(0, 1, one), S_OK); IS(t->appendData(n), S_OK); Text data; IS(t->get_data(&data), S_OK); TEXT_IS(data.b, L"one--llon");
    Ref<IXMLDOMText> rest; IS(t->splitText(3, &rest), S_OK); IS(rest->get_data(&data), S_OK); TEXT_IS(data.b, L"--llon"); IS(top->normalize(), S_OK); XML_IS(top, L"<list><p:n xmlns:p=\"urn:x\"/><one/>one--llon</list>");
    // Into another document, whose objects outlive the first.
    Doc e; if (!make(e)) return; Node moved; IS(top->removeChild(ns, &moved), S_OK); IS(e->appendChild(moved, NULL), S_OK); Node copy; IS(e->cloneNode(VARIANT_TRUE, &copy), S_OK); XML_IS(copy, L"<p:n xmlns:p=\"urn:x\"/>\r\n");
    Ref<IXMLDOMDocument> owner; IS(moved->get_ownerDocument(&owner), S_OK); CHECK(owner.p == (IXMLDOMDocument *)e.p); (void)&d, (void)&top, (void)&a, (void)&pi, (void)&put, (void)&t, (void)&rest, (void)&more, (void)&f, (void)&was; XML_IS(e, L"<p:n xmlns:p=\"urn:x\"/>\r\n");
    Ref<IXMLDOMElement> el; IS(e->get_documentElement(&el), S_OK); Ref<IXMLDOMAttribute> at1, old; IS(e->createAttribute(n, &at1), S_OK); IS(at1->put_value(seven), S_OK); IS(el->setAttributeNode(at1, &old), S_OK); CHECK(!old.p); IS(el->setAttributeNode(at1, &old), S_OK);
    Ref<IXMLDOMAttribute> at2; IS(e->createAttribute(n, &at2), S_OK); IS(el->setAttributeNode(at2, &old), S_OK); CHECK(old.p == at1.p); IS(el->removeAttribute(n), S_OK); IS(el->removeAttribute(n), S_FALSE); XML_IS(el, L"<p:n xmlns:p=\"urn:x\"/>");
}
static void paths() {
    Doc d; if (!read(d, SHOP)) return;
    FINDS(d, L"/shop/item", L"item=Tea item=Milk <11>"); FINDS(d, L"//item", L"item=Tea item=Milk <11> item=a<b"); FINDS(d, L"//item[2]", L"item=Milk <11>"); FINDS(d, L"(//item)[last()]", L"item=a<b"); FINDS(d, L"//item/@id", L"id=1 id=2 id=3");
    FINDS(d, L"//item[@price > 3]", L"item=Milk <11> item=a<b"); FINDS(d, L"//item[@id='1' or @id='3']", L"item=Tea item=a<b"); FINDS(d, L"//item[not(@id=1)][1]", L"item=Milk <11> item=a<b"); FINDS(d, L"//*[starts-with(., 'Mi')]", L"item=Milk <11>");
    FINDS(d, L"/shop/box/ancestor-or-self::*/@*", L"owner=A & B xml:lang=en-US"); FINDS(d, L"//empty/preceding::item[1]", L"item=a<b"); FINDS(d, L"//box/preceding-sibling::item[1]", L"item=Milk <11>"); FINDS(d, L"//item[@id=1]/following::*", L"item=Milk <11> box=a<b item=a<b empty=");
    FINDS(d, L"//empty | //item[1]", L"item=Tea item=a<b empty="); FINDS(d, L"//item[position() mod 2 = 1]", L"item=Tea item=a<b"); FINDS(d, L"//item[@price * 2 = 5]", L"item=Tea"); FINDS(d, L"//item[@price - 1 div 2 = 2]", L"item=Tea");
    FINDS(d, L"//*[count(*) = 2]", L"box=a<b"); FINDS(d, L"/shop[sum(//@price) = 16.5]/item[1]", L"item=Tea"); FINDS(d, L"//item[string-length(normalize-space('  a  b ')) = 3 and @id=1]", L"item=Tea"); FINDS(d, L"//item[translate(., 'aeT', 'AE') = 'EA']", L"item=Tea");
    FINDS(d, L"//item[substring('12345', 2, 3) = '234' and substring-after('a=b','=') = 'b' and concat('x', @id, 'y') = 'x1y']", L"item=Tea"); FINDS(d, L"//item[lang('en')][floor(@price) = 2][round(@price) = 3][ceiling(@price) = 3]", L"item=Tea");
    FINDS(d, L"/comment()", L"#comment= list "); FINDS(d, L"//text()[contains(., '<b')]", L"#cdata-section=a<b"); FINDS(d, L"//nothing", L"none"); FINDS(d, L"//item[", L"error"); FINDS(d, L"count(//item)", L"error"); FINDS(d, L"//u:item", L"error"); FINDS(d, L"//item[name() = 'item' and local-name(..) = 'box']/..", L"box=a<b");
    Node one; Text q(L"shop/box/item"); IS(d->selectSingleNode(q, &one), S_OK); FINDS(one, L".", L"item=a<b"); FINDS(one, L"../empty", L"empty="); FINDS(one, L"/shop/@owner", L"owner=A & B"); Text no(L"no"); Node nothing; IS(d->selectSingleNode(no, &nothing), S_FALSE); CHECK(!nothing.p);
    const wchar_t *spaced = L"<a xmlns='u:1' xmlns:p='u:2'><b>1</b><p:b>2</p:b></a>";
    Doc e; if (read(e, spaced)) { FINDS(e, L"//b", L"none"); Text k(L"SelectionNamespaces"); Value v(L"xmlns:x='u:1' xmlns:y=\"u:2\""); IS(e->setProperty(k, v), S_OK); FINDS(e, L"/x:a/x:b", L"b=1"); FINDS(e, L"//y:*", L"p:b=2"); FINDS(e, L"/x:a/@*", L"none"); }
    // The older patterns: names as they are written, and places from 0.
    Doc o; if (read(o, spaced, CLASS_3)) { FINDS(o, L"//b", L"b=1"); FINDS(o, L"/a/p:b", L"p:b=2"); FINDS(o, L"/a/*[0]", L"b=1"); FINDS(o, L"/a/*[1]", L"p:b=2"); FINDS(o, L"/a/*[end()]", L"p:b=2"); FINDS(o, L"//*[. $eq$ '1' $or$ . = 2]", L"b=1 p:b=2"); }
}
static void files() {
    wchar_t folder[MAX_PATH], path[MAX_PATH]; GetTempPathW(MAX_PATH, folder); swprintf(path, MAX_PATH, L"%lsxml test.xml", folder);
    Doc d; if (!read(d, L"<?xml version=\"1.0\" encoding=\"UTF-8\"?><a>\u00e9\u20ac\xd83d\xde00</a>")) return;
    Value name(path); IS(d->save(name), S_OK); char b[200] = {}; DWORD n = 0; HANDLE h = CreateFileW(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL); ReadFile(h, b, 199, &n, NULL); CloseHandle(h);
    CHECK(!strcmp(b, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\r\n<a>\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80</a>\r\n")); if (failures) printf("  %s\n", b);
    XML_IS(d, L"<?xml version=\"1.0\"?>\r\n<a>\u00e9\u20ac\xd83d\xde00</a>\r\n");
    Doc e; VARIANT_BOOL yes = 0; if (!make(e)) return; IS(e->load(name, &yes), S_OK); IS(yes, VARIANT_TRUE); Text t; IS(e->get_text(&t), S_OK); TEXT_IS(t.b, L"\u00e9\u20ac\xd83d\xde00"); Text u; IS(e->get_url(&u), S_OK); CHECK(u.b);
    // A stream, both ways, and bytes in an array with another encoding.
    Ref<IStream> s; IS(CreateStreamOnHGlobal(NULL, TRUE, &s), S_OK); Value sv(s.p); IS(d->save(sv), S_OK); LARGE_INTEGER zero = {}; s->Seek(zero, STREAM_SEEK_SET, NULL); Doc f; if (make(f)) { yes = 0; IS(f->load(sv, &yes), S_OK); IS(yes, VARIANT_TRUE); IS(f->get_text(&t), S_OK); TEXT_IS(t.b, L"\u00e9\u20ac\xd83d\xde00"); }
    const char latin[] = "<?xml version='1.0' encoding='ISO-8859-1'?><a>\xe9</a>"; SAFEARRAY *a = SafeArrayCreateVector(VT_UI1, 0, sizeof latin - 1); void *p; SafeArrayAccessData(a, &p); memcpy(p, latin, sizeof latin - 1); SafeArrayUnaccessData(a);
    Value av; av.vt = VT_ARRAY | VT_UI1; av.parray = a; yes = 0; IS(e->load(av, &yes), S_OK); IS(yes, VARIANT_TRUE); IS(e->get_text(&t), S_OK); TEXT_IS(t.b, L"\u00e9");
    Value dv(d.p); yes = 0; IS(e->load(dv, &yes), S_OK); IS(yes, VARIANT_TRUE); IS(e->get_text(&t), S_OK); TEXT_IS(t.b, L"\u00e9\u20ac\xd83d\xde00"); DeleteFileW(path);
    // One of 16 bits a character.
    h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); const wchar_t wide[] = L"\ufeff<?xml version=\"1.0\" encoding=\"UTF-16\"?><w>\u20ac</w>"; WriteFile(h, wide, sizeof wide - 2, &n, NULL); CloseHandle(h);
    yes = 0; IS(e->load(name, &yes), S_OK); IS(e->get_text(&t), S_OK); TEXT_IS(t.b, L"\u20ac"); DeleteFileW(path);
}
struct Waiter : IDispatch {
    LONG count = 1; int heard = 0;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **to) override { *to = NULL; if (iid != IID_IUnknown && iid != IID_IDispatch) return E_NOINTERFACE; *to = this; AddRef(); return S_OK; }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++count; }
    ULONG STDMETHODCALLTYPE Release() override { return --count; }
    HRESULT STDMETHODCALLTYPE GetTypeInfoCount(UINT *) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetTypeInfo(UINT, LCID, ITypeInfo **) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetIDsOfNames(REFIID, LPOLESTR *, UINT, LCID, DISPID *) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Invoke(DISPID id, REFIID, LCID, WORD, DISPPARAMS *p, VARIANT *, EXCEPINFO *, UINT *) override { if (id == 0 && p && p->cArgs == 0) heard++; return S_OK; }
};
static void lives() {
    // What the program holds stays without the document, and goes without a trace.
    Waiter w; {
        Doc d; if (!make(d)) return; Value v; v.vt = VT_DISPATCH; v.pdispVal = &w; w.AddRef(); IS(d->put_onreadystatechange(v), S_OK); VARIANT_BOOL yes; Text x(L"<a><b>1</b><b>2</b></a>"); IS(d->loadXML(x, &yes), S_OK); IS(w.heard, 1);
        List l; Text q(L"//b"); IS(d->selectNodes(q, &l), S_OK); Node n; IS(l->get_item(1, &n), S_OK); Text y(L"<c/>"); IS(d->loadXML(y, &yes), S_OK); IS(w.heard, 2); XML_IS(n, L"<b>2</b>"); (void)&d; XML_IS(n, L"<b>2</b>"); Node m; IS(l->get_item(0, &m), S_OK); XML_IS(m, L"<b>1</b>"); CHECK(w.count > 1);
    }
    IS(w.count, 1);
    for (int i = 0; i < 300; i++) { Doc d; if (!read(d, SHOP)) return; List l; Text q(L"//item[@id=2]/.."); d->selectNodes(q, &l); }
    // Many children one after another.
    std::wstring big = L"<r>"; for (int i = 0; i < 20000; i++) big += L"<i n='" + std::to_wstring(i) + L"'/>"; big += L"</r>"; Doc d; if (!read(d, big.c_str())) return; Ref<IXMLDOMElement> top; d->get_documentElement(&top); List l; top->get_childNodes(&l);
    DWORD from = GetTickCount(); long n = 0; for (long i = 0; i < 20000; i++) { Node c; if (l->get_item(i, &c) == S_OK) n++; } IS(n, 20000); CHECK(GetTickCount() - from < 5000); FINDS(d, L"//i[@n=19999]/preceding-sibling::i[1]", L"i=");
}
static const Test tests[] = { { "classes", classes }, { "reading", reading }, { "errors", errors }, { "changing", changing }, { "paths", paths }, { "files", files }, { "lives", lives } };
int main(int n, char **v) { CoInitializeEx(NULL, COINIT_APARTMENTTHREADED); return run_all(tests, sizeof tests / sizeof *tests, n, v); }
