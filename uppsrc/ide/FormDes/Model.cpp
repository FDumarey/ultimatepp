#include "FormDes.h"

namespace Upp {

const FormAction *Form::FindAction(const String& id) const
{
	for(const FormAction& a : action)
		if(a.name == id)
			return &a;
	return NULL;
}

namespace {

[[noreturn]] void Fail(const String& file, int line, const String& msg)
{
	throw CParser::Error(Format("%s(%d): %s", file, line, msg));
}

bool IsCppKeyword(const String& s)
{
	static const char *kw =
		"alignas alignof and asm auto bool break case catch char class const constexpr "
		"continue decltype default delete do double else enum explicit export extern false "
		"float for friend goto if inline int long mutable namespace new noexcept not nullptr "
		"operator or private protected public register return short signed sizeof static "
		"struct switch template this throw true try typedef typeid typename union unsigned "
		"using virtual void volatile while xor";
	static Index<String> x(Split(kw, ' '));
	return x.Find(s) >= 0;
}

struct Parser {
	CParser p;
	String  file;
	String  text; // CParser keeps a pointer into this

	// editors may save a UTF-8 byte order mark
	Parser(const String& src, const String& file)
	:	file(file), text(src.StartsWith("\xef\xbb\xbf") ? src.Mid(3) : src)
	{
		p.Set(~text, ~this->file);
	}

	String Name()
	{
		String s = p.ReadId();
		if(IsCppKeyword(s) || s.Find('$') >= 0)
			p.ThrowError("'" + s + "' cannot be used as a name");
		return s;
	}

	String Qualified()
	{
		String s = p.ReadId();
		while(p.Char2(':', ':'))
			s << "::" << p.ReadId();
		return s;
	}

	String Type()
	{
		String s = Qualified();
		if(p.Char('<')) {
			s << '<' << Type();
			while(p.Char(','))
				s << ", " << Type();
			p.PassChar('>');
			s << '>';
		}
		return s;
	}

	void End() { p.PassChar(';'); }

	void Items(Array<FormItem>& items, bool allow_sub)
	{
		p.PassChar('{');
		while(!p.Char('}')) {
			FormItem& m = items.Add();
			m.line = p.GetLine();
			if(p.Id("item")) {
				m.action = p.ReadId();
				End();
			}
			else
			if(p.Id("separator")) {
				m.kind = FormItem::SEPARATOR;
				End();
			}
			else
			if(allow_sub && p.Id("sub")) {
				m.kind = FormItem::SUB;
				m.text = p.ReadString();
				Items(m.sub, true);
			}
			else
				p.ThrowError(allow_sub ? "expected item, separator or sub"
				                       : "expected item or separator");
		}
	}

	void Action(Form& f)
	{
		FormAction& a = f.action.Add();
		a.line = p.GetLine();
		a.name = Name();
		p.PassChar('{');
		while(!p.Char('}')) {
			if(p.Id("text"))
				a.text = p.ReadString();
			else
			if(p.Id("image"))
				a.image = Qualified();
			else
			if(p.Id("key")) {
				a.key = Qualified();
				while(p.Char('|'))
					a.key << " | " << Qualified();
			}
			else
			if(p.Id("help"))
				a.help = p.ReadString();
			else
				p.ThrowError("expected text, image, key or help");
			End();
		}
		if(IsNull(a.text))
			Fail(file, a.line, "action '" + a.name + "' has no text");
	}

	void Node(FormNode& n)
	{
		n.line = p.GetLine();
		if(p.Id("splitter")) {
			n.kind = FormNode::SPLITTER;
			n.name = Name();
			if(p.Id("vert"))
				n.vert = true;
			else
			if(!p.Id("horz"))
				p.ThrowError("expected horz or vert");
			p.PassChar('{');
			while(!p.Char('}')) {
				if(p.Id("pos")) {
					do
						n.pos.Add(p.ReadInt(0, 10000));
					while(p.Char(','));
					End();
				}
				else
					Node(n.child.Add());
			}
			if(n.child.GetCount() < 2)
				Fail(file, n.line, "splitter '" + n.name + "' needs at least two panes");
			if(n.pos.GetCount() && n.pos.GetCount() != n.child.GetCount() - 1)
				Fail(file, n.line, Format("splitter '%s' with %d panes needs %d positions",
				                          n.name, n.child.GetCount(), n.child.GetCount() - 1));
			for(int i = 1; i < n.pos.GetCount(); i++)
				if(n.pos[i] <= n.pos[i - 1])
					Fail(file, n.line, "splitter positions must increase");
		}
		else
		if(p.Id("tabs")) {
			n.kind = FormNode::TABS;
			n.name = Name();
			p.PassChar('{');
			while(!p.Char('}')) {
				p.PassId("tab");
				String title = p.ReadString();
				FormNode& c = n.child.Add();
				Node(c);
				c.tab = title;
			}
			if(n.child.IsEmpty())
				Fail(file, n.line, "tabs '" + n.name + "' has no tab");
		}
		else
		if(p.IsId("layout") || p.IsId("ctrl")) {
			n.kind = p.Id("layout") ? FormNode::LAYOUT : FormNode::CTRL;
			if(n.kind == FormNode::CTRL)
				p.PassId("ctrl");
			n.name = Name();
			p.PassChar(':');
			n.type = Type();
			End();
		}
		else
			p.ThrowError("expected splitter, tabs, layout or ctrl");
	}

	void Decor(Form& f, int kind)
	{
		FormDecor& d = f.decor.Add();
		d.kind = kind;
		d.line = p.GetLine();
		if(kind == FormDecor::FRAME || kind == FormDecor::SPLITFRAME) {
			d.side = p.ReadId();
			if(findarg(d.side, "left", "top", "right", "bottom") < 0)
				p.ThrowError("expected left, top, right or bottom");
		}
		d.name = Name();
		switch(kind) {
		case FormDecor::STATUSBAR:
			End();
			break;
		case FormDecor::MENUBAR:
		case FormDecor::POPUP:
			Items(d.item, true);
			break;
		case FormDecor::TOOLBAR:
			Items(d.item, false);
			break;
		default:
			p.PassChar(':');
			d.type = Type();
			p.PassChar('{');
			p.PassId("size");
			d.size = p.ReadInt(1, 10000);
			End();
			p.PassChar('}');
		}
	}

	void CheckItems(const Form& f, const Array<FormItem>& items, bool toolbar)
	{
		for(const FormItem& m : items) {
			if(m.kind == FormItem::SUB)
				CheckItems(f, m.sub, toolbar);
			if(m.kind != FormItem::ITEM)
				continue;
			const FormAction *a = f.FindAction(m.action);
			if(!a)
				Fail(file, m.line, "unknown action '" + m.action + "'");
			if(toolbar && IsNull(a->image))
				Fail(file, m.line, "toolbar item '" + m.action + "' needs an action with an image");
		}
	}

	void Unique(Index<String>& used, const String& name, int line)
	{
		if(used.Find(name) >= 0)
			Fail(file, line, "name '" + name + "' is used twice");
		used.Add(name);
	}

	void Names(Index<String>& used, const FormNode& n)
	{
		Unique(used, n.name, n.line);
		for(const FormNode& c : n.child)
			Names(used, c);
	}

	void Check(const Form& f)
	{
		Index<String> used;
		for(const FormAction& a : f.action) {
			Unique(used, a.name, a.line);
			// these would silently override a virtual method of Ctrl or TopWindow
			if(findarg(a.name, "Close", "Layout", "Paint", "Serialize", "Activate",
			           "Deactivate", "Skin", "Updated", "Key", "HotKey", "State") >= 0)
				Fail(file, a.line, "action name '" + a.name + "' is reserved");
		}
		int menubars = 0;
		for(const FormDecor& d : f.decor) {
			Unique(used, d.name, d.line);
			if(d.kind == FormDecor::MENUBAR && ++menubars > 1)
				Fail(file, d.line, "a form can have one menubar");
			CheckItems(f, d.item, d.kind == FormDecor::TOOLBAR);
		}
		if(f.content)
			Names(used, *f.content);
		if(f.base != "TopWindow" && (!IsNull(f.title) || f.sizeable || f.zoomable))
			Fail(file, f.line, "title, sizeable and zoomable need base TopWindow");
	}

	void ReadForm(Form& f)
	{
		f.line = p.GetLine();
		f.name = Name();
		if(p.Char(':'))
			f.base = Type();
		p.PassChar('{');
		while(!p.Char('}')) {
			if(p.Id("title")) {
				f.title = p.ReadString();
				End();
			}
			else
			if(p.Id("size")) {
				f.size.cx = p.ReadInt(1, 10000);
				p.PassChar(',');
				f.size.cy = p.ReadInt(1, 10000);
				End();
			}
			else
			if(p.Id("sizeable")) {
				f.sizeable = true;
				End();
			}
			else
			if(p.Id("zoomable")) {
				f.zoomable = true;
				End();
			}
			else
			if(p.Id("action"))
				Action(f);
			else
			if(p.Id("menubar"))
				Decor(f, FormDecor::MENUBAR);
			else
			if(p.Id("toolbar"))
				Decor(f, FormDecor::TOOLBAR);
			else
			if(p.Id("statusbar"))
				Decor(f, FormDecor::STATUSBAR);
			else
			if(p.Id("frame"))
				Decor(f, FormDecor::FRAME);
			else
			if(p.Id("splitframe"))
				Decor(f, FormDecor::SPLITFRAME);
			else
			if(p.Id("popup"))
				Decor(f, FormDecor::POPUP);
			else
			if(p.Id("content")) {
				if(f.content)
					p.ThrowError("a form can have one content");
				Node(f.content.Create());
			}
			else
				p.ThrowError("unknown keyword in form");
		}
		Check(f);
	}
};

}

}

namespace Upp {

void ParseForms(FormFile& f, const String& text, const String& filename)
{
	f.layouts.Clear();
	f.form.Clear();
	Parser h(text, filename);
	h.p.PassId("forms");
	if(h.p.ReadInt() != 1)
		h.p.ThrowError("unsupported .forms version");
	h.End();
	Index<String> names;
	while(!h.p.IsEof()) {
		if(h.p.Id("layouts")) {
			f.layouts.Add(h.p.ReadString());
			h.End();
		}
		else
		if(h.p.Id("form")) {
			Form& q = f.form.Add();
			h.ReadForm(q);
			h.Unique(names, q.name, q.line);
		}
		else
			h.p.ThrowError("expected layouts or form");
	}
}

static void CheckNodeLayouts(const FormNode& n, const Index<String>& known, const String& filename)
{
	if(n.kind == FormNode::LAYOUT && known.Find(n.type) < 0)
		Fail(filename, n.line, "unknown layout '" + n.type + "'");
	for(const FormNode& c : n.child)
		CheckNodeLayouts(c, known, filename);
}

void CheckLayouts(const FormFile& f, const String& filename)
{
	Index<String> known;
	for(const String& l : f.layouts) {
		String path = AppendFileName(GetFileFolder(filename), l);
		if(!FileExists(path))
			Fail(filename, 1, "layout file not found: " + l);
		for(const String& line : Split(LoadFile(path), '\n')) {
			try {
				CParser p(line);
				if(p.Id("LAYOUT") && p.Char('('))
					known.FindAdd(p.ReadId());
			}
			catch(CParser::Error) {}
		}
	}
	for(const Form& q : f.form)
		if(q.content)
			CheckNodeLayouts(*q.content, known, filename);
}

}
