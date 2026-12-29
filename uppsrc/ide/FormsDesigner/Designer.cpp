#include "FormsDesigner.h"

namespace Upp {

namespace {

// Draws the frame around the element selected in the structure tree
struct Highlight : Ctrl {
	void Paint(Draw& w) override { DrawFrame(w, GetSize(), LtRed()); DrawFrame(w, Rect(GetSize()).Deflated(1), LtRed()); }

	Highlight()                  { Transparent(); IgnoreMouse(); NoWantFocus(); }
};

// The window of the form, at its real size, with an imitated title bar
struct FormCanvas : StaticRect {
	FormView   view;
	Highlight  mark;
	ScrollBars sb;
	Size       formsize = Size(600, 400);
	String     title;
	String     error;
	Ctrl      *marked = NULL;

	int TitleHeight() const { return StdFont().GetCy() + Zy(8); }
	Point Origin() const    { return Point(Zx(12), Zy(12)) - sb.Get(); }

	void Sync()
	{
		sb.SetTotal(formsize + Size(Zx(24), Zy(24) + TitleHeight()));
		sb.SetPage(GetSize());
		Point p = Origin();
		view.SetRect(p.x, p.y + TitleHeight(), formsize.cx, formsize.cy);
		view.Show(IsNull(error));
		SyncMark();
		Refresh();
	}

	void SyncMark()
	{
		bool on = marked && IsNull(error) && marked->IsVisible();
		mark.Show(on);
		if(on) {
			Rect r = marked->GetScreenRect();
			r.Offset(-GetScreenView().TopLeft());
			mark.SetRect(r);
		}
	}

	void Mark(Ctrl *c)
	{
		marked = c;
		// wait until a tab switch has been laid out
		PostCallback([this] { SyncMark(); });
	}

	void Paint(Draw& w) override
	{
		w.DrawRect(GetSize(), SColorShadow());
		if(!IsNull(error)) {
			w.DrawRect(GetSize(), SColorPaper());
			DrawSmartText(w, Zx(8), Zy(8), GetSize().cx - Zx(16), "\1" + DeQtf(error), StdFont(), SColorText());
			return;
		}
		Point p = Origin();
		w.DrawRect(p.x, p.y, formsize.cx, TitleHeight(), SColorHighlight());
		w.DrawText(p.x + Zx(8), p.y + Zy(4), title, StdFont().Bold(), SColorHighlightText());
		w.DrawRect(p.x, p.y + TitleHeight(), formsize.cx, formsize.cy, SColorFace());
	}

	void Layout() override                          { Sync(); }
	void MouseWheel(Point, int zdelta, dword) override { sb.WheelY(zdelta); }

	FormCanvas()
	{
		Add(view);
		Add(mark);
		mark.Hide();
		AddFrame(sb);
		sb.WhenScroll = [this] { Sync(); };
	}
};

struct FormsDesigner : IdeDesigner, ParentCtrl {
	String      filename;
	FormFile    file;
	FormLayouts layouts;
	Splitter    split;
	TreeCtrl    tree;
	FormCanvas  canvas;
	MenuBar     tool;
	int         current = -1;

	// for each tree node: form index and element name
	VectorMap<int, Tuple<int, String>> node;

	String GetFileName() const override      { return filename; }
	void   Save() override                   {} // phase 2: the view does not edit
	Ctrl&  DesignerCtrl() override           { return *this; }
	void   EditMenu(Bar& bar) override       { Commands(bar); }

	void Commands(Bar& bar)
	{
		bar.Add(current >= 0, "Preview form", [this] { Preview(); });
		bar.Add("Reload", [this] { Load(); });
	}

	void Preview()
	{
		if(current >= 0)
			ShowFormPreview(file.form[current], layouts);
	}

	void Add(int parent, int form, const String& name, const String& text)
	{
		int id = tree.Add(parent, Image(), text);
		node.Add(id, MakeTuple(form, name));
	}

	void AddNode(int parent, int form, const FormNode& n)
	{
		static const char *kind[] = { "splitter", "tabs", "layout", "ctrl" };
		String text = n.name + " : " + (n.kind == FormNode::SPLITTER ? String(n.vert ? "splitter vert" : "splitter horz")
		                                : n.kind == FormNode::TABS ? String(kind[n.kind])
		                                : n.type);
		int id = tree.Add(parent, Image(), text);
		node.Add(id, MakeTuple(form, n.name));
		for(const FormNode& c : n.child)
			AddNode(id, form, c);
		tree.Open(id);
	}

	void FillTree()
	{
		static const char *kind[] = { "menubar", "toolbar", "statusbar", "frame", "splitframe", "popup" };
		tree.Clear();
		node.Clear();
		tree.SetRoot(Image(), GetFileTitle(filename) + ".forms");
		for(int i = 0; i < file.form.GetCount(); i++) {
			const Form& f = file.form[i];
			int id = tree.Add(0, Image(), f.name + " : " + f.base);
			node.Add(id, MakeTuple(i, String()));
			for(const FormDecor& d : f.decor)
				Add(id, i, d.name, d.name + " : " + kind[d.kind] + (IsNull(d.side) ? String() : " " + d.side));
			if(f.content)
				AddNode(id, i, *f.content);
			tree.Open(id);
		}
		tree.Open(0);
	}

	void Show(int form)
	{
		if(form == current)
			return;
		current = form;
		canvas.marked = NULL;
		const Form& f = file.form[form];
		canvas.formsize = f.size.cx > 0 ? Size(Zx(f.size.cx), Zy(f.size.cy)) : Size(Zx(600), Zy(400));
		canvas.title = Nvl(f.title, f.name);
		canvas.view.Build(f, layouts);
		canvas.Sync();
		SyncBar();
	}

	void Selected()
	{
		int q = tree.IsCursor() ? node.Find(tree.GetCursor()) : -1;
		if(q < 0)
			return;
		Show(node[q].a);
		canvas.view.Reveal(node[q].b);
		canvas.Mark(canvas.view.Find(node[q].b));
	}

	void SyncBar()                           { tool.Set([this](Bar& bar) { Commands(bar); }); }

	void Load()
	{
		canvas.marked = NULL;
		canvas.view.Clear();
		current = -1;
		canvas.error.Clear();
		try {
			ParseForms(file, LoadFile(filename), filename);
			layouts.Load(file, filename);
			CheckLayouts(file, filename);
		}
		catch(CParser::Error& e) {
			file.form.Clear();
			canvas.error = e + "\n\nUse \"Edit as text\" to correct the file.";
		}
		FillTree();
		if(file.form.GetCount())
			Show(0);
		canvas.Sync();
		SyncBar();
	}

	FormsDesigner()
	{
		AddFrame(tool);
		ParentCtrl::Add(split.SizePos());
		split.Horz(tree, canvas);
		split.SetPos(2200);
		tree.WhenSel = [this] { Selected(); };
	}
};

bool IsFormsFile(const char *path)           { return ToLower(GetFileExt(path)) == ".forms"; }

struct FormsDesignerModule : IdeModule {
	String GetID() override                  { return "FormsDesignerModule"; }

	Image FileIcon(const char *path) override
	{
		return IsFormsFile(path) ? LayImg::Layout() : Null;
	}

	IdeDesigner *CreateDesigner(const char *path, byte) override
	{
		if(!IsFormsFile(path) || !FileExists(path) || GetFileLength(path) == 0)
			return NULL; // a new file is written as text first
		FormsDesigner *d = new FormsDesigner;
		d->filename = path;
		d->Load();
		return d;
	}
};

}

}

void RegisterFormsDesigner()
{
	RegisterIdeModule(Upp::Single<Upp::FormsDesignerModule>());
}
