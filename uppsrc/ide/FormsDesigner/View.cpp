#include "FormsDesigner.h"

namespace Upp {

void FormLayouts::Load(const FormFile& f, const String& forms_path)
{
	layout.Clear();
	for(const String& file : f.layouts) {
		String text = LoadFile(AppendFileName(GetFileFolder(forms_path), file));
		try {
			CParser p(text);
			if(p.Char('#') && p.Id("ifdef")) {
				if(!p.Id("LAYOUTFILE"))
					p.Id("LAYOUT");
			}
			while(!p.IsEof()) {
				LayoutData& l = layout.Add();
				l.SetCharset(CHARSET_UTF8);
				l.Read(p);
				if(p.Char('#'))
					p.Id("endif");
			}
		}
		catch(CParser::Error& e) {
			throw CParser::Error(file + ": " + e);
		}
	}
}

LayoutData *FormLayouts::Find(const String& name)
{
	for(LayoutData& l : layout)
		if(l.name == name)
			return &l;
	return NULL;
}

Image ActionImage(const String& id)
{
	String name = id;
	if(name.TrimStart("Upp::"), name.TrimStart("CtrlImg::")) {
		int q = CtrlImg::Find(name);
		if(q >= 0)
			return CtrlImg::Get(q);
	}
	return IsNull(id) ? Image() : CtrlImg::help(); // image of the user's own .iml
}

namespace {

// One control of a layout, painted the same way as in the layout designer
struct LayoutItemView : Ctrl {
	LayoutItem *item = NULL;

	void Paint(Draw& w) override { item->Paint(w, GetSize()); }
};

// Stands in for a control class the designer cannot create
struct Placeholder : Ctrl {
	String text;

	void Paint(Draw& w) override
	{
		Size sz = GetSize();
		w.DrawRect(sz, SColorFace());
		DrawFrame(w, sz, SColorShadow());
		Size tsz = GetTextSize(text, StdFont());
		w.DrawText((sz.cx - tsz.cx) / 2, (sz.cy - tsz.cy) / 2, text, StdFont(), SColorText());
	}
};

// Good enough for showing the accelerator next to a menu item
dword ActionKey(const String& s)
{
	dword key = 0;
	for(String part : Split(s, '|')) {
		part = TrimBoth(part);
		if(!part.TrimStart("K_"))
			return 0;
		for(;;) {
			if(part.TrimStart("CTRL"))
				key |= K_CTRL;
			else
			if(part.TrimStart("SHIFT"))
				key |= K_SHIFT;
			else
			if(part.TrimStart("ALT"))
				key |= K_ALT;
			else
				break;
			part.TrimStart("_");
		}
		if(part.GetCount() == 1 && IsAlpha(part[0]))
			key |= K_A + ToUpper(part[0]) - 'A';
		else
		if(part.GetCount() > 1 && part[0] == 'F' && IsDigit(part[1])) {
			static const dword f[] = { K_F1, K_F2, K_F3, K_F4, K_F5, K_F6,
			                           K_F7, K_F8, K_F9, K_F10, K_F11, K_F12 };
			int n = StrInt(part.Mid(1));
			if(n >= 1 && n <= 12)
				key |= f[n - 1];
		}
	}
	return key;
}

}

void FormView::Clear()
{
	ClearFrames();
	while(GetFirstChild())
		GetFirstChild()->Remove();
	named.Clear();
	tabbed.Clear();
	parent.Clear();
	splitframes.Clear();
	owned.Clear();
	usc.Clear();
	form = NULL;
}

Ctrl *FormView::Find(const String& name) const
{
	return named.Get(name, NULL);
}

void FormView::Reveal(const String& name)
{
	for(String n = name; !IsNull(n); n = parent.Get(n, String())) {
		int q = tabbed.Find(n);
		if(q >= 0)
			tabbed[q].a->Set(tabbed[q].b);
	}
}

Ctrl& FormView::MakeCtrl(const String& type, const String& name)
{
	String t = type;
	t.TrimStart("Upp::");
	if(t == "LineEdit")   return Make<LineEdit>();
	if(t == "DocEdit")    return Make<DocEdit>();
	if(t == "EditString") return Make<EditString>();
	if(t == "EditInt")    return Make<EditInt>();
	if(t == "EditDouble") return Make<EditDouble>();
	if(t == "DropList")   return Make<DropList>();
	if(t == "TreeCtrl")   return Make<TreeCtrl>();
	if(t == "ArrayCtrl")  return Make<ArrayCtrl>();
	if(t == "ColumnList") return Make<ColumnList>();
	if(t == "HeaderCtrl") return Make<HeaderCtrl>();
	if(t == "Button") {
		Button& b = Make<Button>();
		b.SetLabel(name);
		return b;
	}
	if(t == "Option") {
		Option& o = Make<Option>();
		o.SetLabel(name);
		return o;
	}
	if(t != "ParentCtrl" && LayoutTypes().Find(t) >= 0) {
		// drawn by the Paint method of the .usc description, as in layouts
		LayoutItem& item = usc.Add();
		item.charset = CHARSET_UTF8;
		item.hide = false;
		item.Create(t);
		item.variable = name;
		LayoutItemView& v = Make<LayoutItemView>();
		v.item = &item;
		return v;
	}
	Placeholder& p = Make<Placeholder>();
	p.text = t == "ParentCtrl" ? name : name + " : " + type;
	return p;
}

Ctrl& FormView::MakeLayout(LayoutData& l, int depth)
{
	ParentCtrl& pane = Make<ParentCtrl>();
	auto Z = [](Ctrl::Logc c, bool horz) {
		int a = c.GetA(), b = c.GetB();
		return Ctrl::Logc(c.GetAlign(), horz ? HorzLayoutZoom(a) : VertLayoutZoom(a),
		                  horz ? HorzLayoutZoom(b) : VertLayoutZoom(b));
	};
	for(LayoutItem& src : l.item) {
		Ctrl *c = NULL;
		String type = src.type, base;
		if(depth < 8 && type.TrimStart("With") && type.Find('<') >= 0) {
			base = type.Left(type.Find('<'));
			if(LayoutData *sub = layouts->Find(base))
				c = &MakeLayout(*sub, depth + 1);
		}
		if(!c) {
			LayoutItemView& v = Make<LayoutItemView>();
			v.item = &src;
			c = &v;
		}
		pane.Add(*c);
		c->SetPos(Ctrl::LogPos(Z(src.pos.x, true), Z(src.pos.y, false)));
	}
	return pane;
}

Ctrl& FormView::MakeNode(const FormNode& n)
{
	Ctrl *result;
	if(n.kind == FormNode::SPLITTER) {
		Splitter& s = Make<Splitter>();
		if(n.vert)
			s.Vert();
		else
			s.Horz();
		for(const FormNode& c : n.child)
			s << MakeNode(c);
		for(int pass = 0; pass < 2; pass++)
			for(int i = 0; i < n.pos.GetCount(); i++)
				s.SetPos(n.pos[i], i);
		result = &s;
	}
	else
	if(n.kind == FormNode::TABS) {
		TabCtrl& t = Make<TabCtrl>();
		for(int i = 0; i < n.child.GetCount(); i++) {
			const FormNode& c = n.child[i];
			t.Add(MakeNode(c).SizePos(), c.tab);
			tabbed.Add(c.name, MakeTuple(&t, i));
		}
		result = &t;
	}
	else
	if(n.kind == FormNode::LAYOUT) {
		LayoutData *l = layouts->Find(n.type);
		result = l ? &MakeLayout(*l, 0) : &MakeCtrl(n.type, n.name);
	}
	else
		result = &MakeCtrl(n.type, n.name);
	for(const FormNode& c : n.child)
		parent.Add(c.name, n.name);
	named.Add(n.name, result);
	return *result;
}

void FormView::Items(Bar& bar, const Array<FormItem>& items)
{
	for(const FormItem& m : items)
		if(m.kind == FormItem::SEPARATOR)
			bar.Separator();
		else
		if(m.kind == FormItem::SUB)
			bar.Sub(m.text, [this, &m](Bar& bar) { Items(bar, m.sub); });
		else
		if(const FormAction *a = form->FindAction(m.action)) {
			Bar::Item& item = bar.Add(a->text, ActionImage(a->image), Event<>());
			if(dword key = ActionKey(a->key))
				item.Key(key);
			if(!IsNull(a->help))
				item.Help(a->help);
		}
}

void FormView::Build(const Form& f, FormLayouts& l)
{
	Clear();
	form = &f;
	layouts = &l;
	for(const FormDecor& d : f.decor)
		switch(d.kind) {
		case FormDecor::MENUBAR: {
			MenuBar& m = Make<MenuBar>();
			AddFrame(m);
			m.Set([this, &d](Bar& bar) { Items(bar, d.item); });
			named.Add(d.name, &m);
			break;
		}
		case FormDecor::TOOLBAR: {
			ToolBar& t = Make<ToolBar>();
			AddFrame(t);
			t.Set([this, &d](Bar& bar) { Items(bar, d.item); });
			named.Add(d.name, &t);
			break;
		}
		case FormDecor::STATUSBAR: {
			StatusBar& s = Make<StatusBar>();
			AddFrame(s);
			s = d.name;
			named.Add(d.name, &s);
			break;
		}
		case FormDecor::FRAME: {
			Ctrl& c = MakeCtrl(d.type, d.name);
			if(d.side == "left" || d.side == "right") {
				FrameLR<ParentCtrl> *w = d.side == "left"
					? static_cast<FrameLR<ParentCtrl> *>(&Make<FrameLeft<ParentCtrl>>())
					: static_cast<FrameLR<ParentCtrl> *>(&Make<FrameRight<ParentCtrl>>());
				AddFrame(w->Width(Zx(d.size)));
				w->Add(c.SizePos());
			}
			else {
				FrameTB<ParentCtrl> *w = d.side == "top"
					? static_cast<FrameTB<ParentCtrl> *>(&Make<FrameTop<ParentCtrl>>())
					: static_cast<FrameTB<ParentCtrl> *>(&Make<FrameBottom<ParentCtrl>>());
				AddFrame(w->Height(Zy(d.size)));
				w->Add(c.SizePos());
			}
			named.Add(d.name, &c);
			break;
		}
		case FormDecor::SPLITFRAME: {
			Ctrl& c = MakeCtrl(d.type, d.name);
			SplitterFrame& s = splitframes.Add();
			if(d.side == "left")
				s.Left(c, Zx(d.size));
			else
			if(d.side == "right")
				s.Right(c, Zx(d.size));
			else
			if(d.side == "top")
				s.Top(c, Zy(d.size));
			else
				s.Bottom(c, Zy(d.size));
			AddFrame(s);
			named.Add(d.name, &c);
			break;
		}
		}
	if(f.content)
		Add(MakeNode(*f.content).SizePos());
}

void ShowFormPreview(const Form& form, FormLayouts& layouts)
{
	TopWindow w;
	FormView view;
	view.Build(form, layouts);
	w.Add(view.SizePos());
	w.Title(Nvl(form.title, form.name) + " - preview");
	w.Sizeable().Zoomable();
	Size sz = form.size.cx > 0 ? Size(Zx(form.size.cx), Zy(form.size.cy)) : Size(Zx(600), Zy(400));
	w.SetRect(sz);
	w.Run(true);
}

}
