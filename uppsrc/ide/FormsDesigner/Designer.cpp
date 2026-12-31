#include "FormsDesigner.h"

// icons of TheIDE, linked from the ide package
#define IMAGECLASS IdeImg
#define IMAGEFILE  <ide/ide.iml>
#include <Draw/iml_header.h>

Upp::Event<const Upp::String&, const Upp::String&> FormsEditLayout;
Upp::Event<const Upp::String&, const Upp::String&, const Upp::String&> FormsGotoHandler;
Upp::Event<const Upp::String&, const Upp::String&, const Upp::Vector<Upp::String>&,
           Upp::Vector<bool>&> FormsCheckHandlers;
Upp::Event<Upp::Vector<Upp::String>&> FormsCustomCtrls;

namespace Upp {

namespace {

const char *sTools[] = { // in alphabetical order
	"ArrayCtrl", "Button", "DocEdit", "DropList", "EditString", "Frame", "Layout",
	"LineEdit", "Menubar", "Option", "Panel", "Popup menu", "SplitterFrame",
	"Statusbar", "Tabs", "Toolbar", "TreeCtrl"
};

const char *sDnD = "formdes";

struct FormCanvas;

// What the canvas needs from the designer
struct CanvasOwner {
	virtual void   Select(const String& name) = 0;
	virtual String Selected() const = 0;
	virtual void   Activate(const String& name) = 0;           // double click
	virtual void   SplitterMoved(const String& name, const Vector<int>& pos) = 0;
	virtual void   StartMove() = 0;
	// Where a drop at this point would go; applies it if "paste" is true
	virtual Rect   Drop(Point p, bool paste) = 0;
	virtual Form  *CurrentForm() = 0;
	virtual void   DesignKey(dword key) = 0;
	virtual void   Context(const String& name) = 0;          // right click
};

// Transparent layer over the form: the widgets below are only shown, all mouse
// input is handled here
struct Glass : Ctrl {
	CanvasOwner *owner = NULL;
	FormView    *view = NULL;
	Splitter    *splitter = NULL; // being resized
	String       splitter_name;
	int          splitter_index = 0;
	Rect         drop = Null;

	Rect RectOf(Ctrl *c) const
	{
		Rect r = c->GetScreenRect();
		r.Offset(-GetScreenRect().TopLeft());
		return r;
	}

	// Smallest visible element at the point; empty for the form itself
	String Hit(Point p) const
	{
		String found;
		int64 best = INT64_MAX;
		for(int i = 0; i < view->Named().GetCount(); i++) {
			Ctrl *c = view->Named()[i];
			if(!c->IsVisible())
				continue;
			Rect r = RectOf(c);
			int64 area = (int64)r.Width() * r.Height();
			if(r.Contains(p) && area < best) {
				best = area;
				found = view->Named().GetKey(i);
			}
		}
		return found;
	}

	// Splitter whose bar is at the point
	bool FindBar(Point p, String& name, int& index) const
	{
		Form *f = owner->CurrentForm();
		if(!f)
			return false;
		for(int i = 0; i < view->Named().GetCount(); i++) {
			Ctrl *c = view->Named()[i];
			if(!dynamic_cast<Splitter *>(c) || !c->IsVisible())
				continue;
			FormNode *n = FindNode(*f, view->Named().GetKey(i));
			if(!n)
				continue;
			for(int k = 0; k + 1 < n->child.GetCount(); k++) {
				Ctrl *a = view->Find(n->child[k].name);
				if(!a)
					continue;
				Rect r = RectOf(a);
				Rect bar = n->vert ? Rect(r.left, r.bottom - DPI(3), r.right, r.bottom + DPI(8))
				                   : Rect(r.right - DPI(3), r.top, r.right + DPI(8), r.bottom);
				if(bar.Contains(p)) {
					name = n->name;
					index = k;
					return true;
				}
			}
		}
		return false;
	}

	void Paint(Draw& w) override
	{
		auto Frame = [&](const Rect& r, Color c) {
			DrawFrame(w, r, c);
			DrawFrame(w, r.Deflated(1), c);
		};
		Ctrl *c = view->Find(owner->Selected());
		if(c && c->IsVisible())
			Frame(RectOf(c), LtRed());
		if(!IsNull(drop))
			Frame(drop, LtBlue());
	}

	Image CursorImage(Point p, dword) override
	{
		String name;
		int i;
		if(FindBar(p, name, i)) {
			FormNode *n = FindNode(*owner->CurrentForm(), name);
			return n->vert ? Image::SizeVert() : Image::SizeHorz();
		}
		return Image::Arrow();
	}

	void LeftDown(Point p, dword keyflags) override
	{
		SetWantFocus();
		if(FindBar(p, splitter_name, splitter_index)) {
			splitter = dynamic_cast<Splitter *>(view->Find(splitter_name));
			SetCapture();
			return;
		}
		// let tabs switch pages when their header is clicked
		for(Ctrl *c : view->Named().GetValues())
			if(TabCtrl *t = dynamic_cast<TabCtrl *>(c))
				if(t->IsVisible() && RectOf(t).Contains(p)) {
					Ctrl *tc = t;
					tc->LeftDown(p - RectOf(t).TopLeft(), keyflags);
					tc->LeftUp(p - RectOf(t).TopLeft(), keyflags);
				}
		owner->Select(Hit(p));
	}

	void MouseMove(Point p, dword) override
	{
		if(splitter && HasCapture()) {
			Point q = p - RectOf(splitter).TopLeft();
			splitter->SetPos(splitter->ClientToPos(q), splitter_index);
			Refresh();
		}
	}

	void LeftUp(Point, dword) override
	{
		if(!splitter)
			return;
		Vector<int> pos;
		if(FormNode *n = FindNode(*owner->CurrentForm(), splitter_name))
			for(int i = 0; i + 1 < n->child.GetCount(); i++)
				pos.Add(splitter->GetPos(i));
		splitter = NULL;
		owner->SplitterMoved(splitter_name, pos);
	}

	void CancelMode() override                  { splitter = NULL; }

	void RightDown(Point p, dword) override     { owner->Context(Hit(p)); }

	void LeftDrag(Point p, dword) override
	{
		if(!splitter)
			owner->StartMove();
	}

	void LeftDouble(Point p, dword) override    { owner->Activate(Hit(p)); }

	void DragAndDrop(Point p, PasteClip& d) override
	{
		if(!d.IsAvailable(sDnD))
			return;
		d.Accept();
		drop = d.IsPaste() ? Rect(Null) : owner->Drop(p, false);
		if(d.IsPaste())
			owner->Drop(p, true);
		Refresh();
	}

	void DragLeave() override                   { drop = Null; Refresh(); }

	bool Key(dword key, int) override
	{
		if(key == K_DELETE) {
			owner->DesignKey(key);
			return true;
		}
		return false;
	}

	Glass()                                     { Transparent(); }
};

// The window of the form, at its real size, with an imitated title bar
struct FormCanvas : StaticRect {
	FormView   view;
	Glass      glass;
	ScrollBars sb;
	Size       formsize = Size(600, 400);
	String     title;
	String     error;

	int TitleHeight() const { return StdFont().GetCy() + Zy(8); }
	Point Origin() const    { return Point(Zx(12), Zy(12)) - sb.Get(); }

	void Sync()
	{
		sb.SetTotal(formsize + Size(Zx(24), Zy(24) + TitleHeight()));
		sb.SetPage(GetSize());
		Point p = Origin();
		view.SetRect(p.x, p.y + TitleHeight(), formsize.cx, formsize.cy);
		glass.SetRect(p.x, p.y + TitleHeight(), formsize.cx, formsize.cy);
		view.Show(IsNull(error));
		glass.Show(IsNull(error));
		Refresh();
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

	void Layout() override                             { Sync(); }
	void MouseWheel(Point, int zdelta, dword) override { sb.WheelY(zdelta); }
	// a click on the title bar or beside the window selects the form
	void LeftDown(Point, dword) override               { glass.owner->Select(String()); }

	FormCanvas()
	{
		Add(view);
		Add(glass);
		glass.view = &view;
		AddFrame(sb);
		sb.WhenScroll = [this] { Sync(); };
	}
};

struct ToolList : ArrayCtrl {
	ToolList()
	{
		AddColumn("Toolbox");
		NoHeader();
		Tip("Drag onto the form, or double-click to add at the selection");
		NoVertGrid();
	}

	// the built in tools and the controls of the project, alphabetically
	void Fill(const Vector<String>& custom)
	{
		Index<String> all;
		for(const char *s : sTools)
			all.Add(s);
		for(const String& s : custom)
			all.FindAdd(s);
		Vector<String> sorted = all.PickKeys();
		Upp::Sort(sorted);
		Clear();
		for(const String& s : sorted)
			Add(s);
	}
};

void SetupTitle(Label& title, const char *text)
{
	title.SetLabel(text);
	title.SetFont(StdFont().Bold());
	title.SetInk(IsDarkTheme() ? LtBlue() : Blue());
}

int TitleCy() { return StdFont().GetCy() + Zy(8); }

// The list of tools below its title
struct Toolbox : ParentCtrl {
	Label    title;
	ToolList list;

	Toolbox()
	{
		int cy = TitleCy();
		SetupTitle(title, "Toolbox");
		Add(title.HSizePos(Zx(4), 0).TopPos(0, cy));
		Add(list.HSizePos().VSizePos(cy, 0));
	}
};

struct FormsDesigner : IdeDesigner, ParentCtrl, CanvasOwner {
	String         filename;
	FormFile       file;
	FormLayouts    layouts;
	ToolBar        bar;
	Splitter       split, leftsplit, rightsplit;
	Toolbox        toolbox;
	ParentCtrl     treebox;         // title and structure
	Label          treetitle;
	TreeCtrl       tree;
	FormCanvas     canvas;
	ParentCtrl     propbox;         // title and properties
	Label          proptitle;
	PropertyPanel  props;
	ParentCtrl     handlerbox;      // title and handlers
	Label          handlertitle;
	HandlerPanel   handlers;
	String         checked;         // form and actions that "exists" belongs to
	Vector<bool>   exists;          // which handlers are in the sources
	Vector<String> custom;          // control classes of the project

	int            current = 0;     // form
	String         selected;        // element of that form, empty for the form itself
	String         saved;           // canonical text of what is on disk
	Vector<String> undo, redo;
	bool           broken = false;  // the file could not be read
	bool           comments = false;
	bool           filling = false;
	String         dragtool, dragelement;

	// for each tree node: form index and element name
	VectorMap<int, Tuple<int, String>> node;

	String GetFileName() const override      { return filename; }
	Ctrl&  DesignerCtrl() override           { return *this; }
	void   EditMenu(Bar& menu) override      { Commands(menu); }

	Form  *CurrentForm() override
	{
		return !broken && current >= 0 && current < file.form.GetCount() ? &file.form[current] : NULL;
	}

	String Selected() const override         { return selected; }

	void Save() override
	{
		if(broken)
			return;
		props.Flush();
		String text = SaveForms(file);
		if(text != saved) {
			if(!SaveChangedFileFinish(filename, text))
				return;
			saved = text;
		}
		try { // writes only if the header is out of date
			UpdateFormsHeader(filename);
		}
		catch(CParser::Error& e) {
			PutConsole(e);
		}
	}

	// ---- changes, undo

	bool Parse(const String& text, String& error)
	{
		try {
			FormFile f;
			ParseForms(f, text, filename);
			CheckLayouts(f, filename);
		}
		catch(CParser::Error& e) {
			error = e;
			int q = error.Find("): ");
			if(q >= 0)
				error = error.Mid(q + 3);
			return false;
		}
		return true;
	}

	void Restore(const String& text)
	{
		canvas.view.Clear();
		ParseForms(file, text, filename);
		layouts.Load(file, filename);
	}

	// Asked once before the first change of a file with comments
	bool KeepGoing()
	{
		if(comments && !PromptYesNo("Comments in this file are lost when the designer saves it.&Continue?"))
			return false;
		comments = false;
		return true;
	}

	static bool HasComments(const String& text)
	{
		bool quoted = false;
		for(const char *q = text; *q; q++)
			if(quoted) {
				if(*q == '\\' && q[1])
					q++;
				else
				if(*q == '\"')
					quoted = false;
			}
			else
			if(*q == '\"')
				quoted = true;
			else
			if(*q == '/' && (q[1] == '/' || q[1] == '*'))
				return true;
		return false;
	}

	// Runs an edit; it is taken back if the result is not a valid .forms file
	bool Apply(Event<Form&> change, const String& select)
	{
		if(!CurrentForm() || !KeepGoing())
			return false;
		String before = SaveForms(file);
		change(*CurrentForm());
		String after = SaveForms(file);
		String error;
		if(after == before)
			return false;
		bool ok = Parse(after, error);
		Restore(ok ? after : before);
		if(ok) {
			undo.Add(before);
			redo.Clear();
			selected = select;
		}
		Rebuild();
		if(!ok)
			Exclamation(DeQtf(error));
		return ok;
	}

	void UndoRedo(Vector<String>& from, Vector<String>& to)
	{
		if(broken || from.IsEmpty())
			return;
		to.Add(SaveForms(file));
		Restore(from.Pop());
		current = min(current, file.form.GetCount() - 1);
		Rebuild();
	}

	// ---- view

	void Rebuild()
	{
		Form *f = CurrentForm();
		if(f) {
			canvas.formsize = f->size.cx > 0 ? Size(Zx(f->size.cx), Zy(f->size.cy)) : Size(Zx(600), Zy(400));
			canvas.title = Nvl(f->title, f->name);
			canvas.view.Build(*f, layouts);
			if(!FindNode(*f, selected) && !FindDecor(*f, selected))
				selected.Clear();
		}
		FillTree();
		canvas.Sync();
		SyncSelection();
		SyncHandlers();
		SyncBar();
	}

	// the actions of the form; the ones whose handler is written show bold
	void SyncHandlers()
	{
		Vector<String> actions;
		Form *f = CurrentForm();
		if(f)
			for(const FormAction& a : f->action)
				actions.Add(a.name);
		// the sources cannot change while this designer is open, so look only once
		String key = f ? f->name + ":" + Join(actions, ",") : String();
		if(key != checked) {
			checked = key;
			exists.Clear();
			if(f && FormsCheckHandlers && actions.GetCount())
				FormsCheckHandlers(filename, f->name, actions, exists);
		}
		handlers.Set(actions, exists);
	}

	void TreeMenu(Bar& menu)
	{
		int q = tree.IsCursor() ? node.Find(tree.GetCursor()) : -1;
		String name = q >= 0 ? node[q].b : String();
		Form *f = CurrentForm();
		auto Item = [&](const char *text, const Image& img, int delta) {
			// posted: moving rebuilds the tree that shows this menu
			menu.Add(f && CanMove(*f, name, delta), text, img,
			         [this, name, delta] { PostCallback([this, name, delta] { Move(name, delta); }); });
		};
		Item("Move Up", IdeImg::arrow_up(), -1);
		Item("Move Down", IdeImg::arrow_down(), 1);
	}

	void AddNode(int parent, int form, const FormNode& n)
	{
		String kind = n.kind == FormNode::SPLITTER ? String(n.vert ? "splitter vert" : "splitter horz")
		              : n.kind == FormNode::TABS ? String("tabs") : n.type;
		int id = tree.Add(parent, Image(), n.name + " : " + kind);
		node.Add(id, MakeTuple(form, n.name));
		for(const FormNode& c : n.child)
			AddNode(id, form, c);
		tree.Open(id);
	}

	void FillTree()
	{
		static const char *kind[] = { "menubar", "toolbar", "statusbar", "frame", "splitframe", "popup" };
		filling = true;
		tree.Clear();
		node.Clear();
		tree.SetRoot(Image(), GetFileTitle(filename) + ".forms");
		int cursor = -1;
		for(int i = 0; i < file.form.GetCount(); i++) {
			const Form& f = file.form[i];
			int id = tree.Add(0, Image(), f.name + " : " + f.base);
			node.Add(id, MakeTuple(i, String()));
			for(const FormDecor& d : f.decor) {
				int q = tree.Add(id, Image(), d.name + " : " + kind[d.kind] + (IsNull(d.side) ? String() : " " + d.side));
				node.Add(q, MakeTuple(i, d.name));
			}
			if(f.content)
				AddNode(id, i, *f.content);
			tree.Open(id);
		}
		tree.Open(0);
		for(int i = 0; i < node.GetCount(); i++)
			if(node[i].a == current && node[i].b == selected)
				cursor = node.GetKey(i);
		if(cursor >= 0)
			tree.SetCursor(cursor);
		filling = false;
	}

	void SyncSelection()
	{
		canvas.view.Reveal(selected);
		SyncProperties();
		canvas.PostCallback([this] { canvas.glass.Refresh(); });
	}

	void Select(const String& name) override
	{
		props.Flush();
		selected = name;
		filling = true;
		for(int i = 0; i < node.GetCount(); i++)
			if(node[i].a == current && node[i].b == name)
				tree.SetCursor(node.GetKey(i));
		filling = false;
		SyncSelection();
		SyncBar();
	}

	void TreeSelected()
	{
		int q = !filling && tree.IsCursor() ? node.Find(tree.GetCursor()) : -1;
		if(q < 0)
			return;
		String name = node[q].b;
		if(node[q].a != current) {
			current = node[q].a;
			selected = name;
			// not from inside the tree's own event
			PostCallback([this] { Rebuild(); });
			return;
		}
		selected = name;
		SyncSelection();
		SyncBar();
	}

	// ---- properties

	static bool IsName(const String& s)
	{
		if(IsNull(s) || IsDigit(s[0]))
			return false;
		for(int c : s)
			if(!(IsAlNum(c) || c == '_'))
				return false;
		return true;
	}

	static bool IsType(const String& s)
	{
		for(int c : s)
			if(!(IsAlNum(c) || findarg(c, '_', ':', '<', '>', ',', ' ') >= 0))
				return false;
		return !IsNull(s);
	}

	// Names of the layouts in all .lay files of the folder, with their file
	VectorMap<String, String> AllLayouts() const
	{
		VectorMap<String, String> r;
		for(FindFile ff(AppendFileName(GetFileFolder(filename), "*.lay")); ff; ff.Next())
			for(const String& line : Split(LoadFile(ff.GetPath()), '\n'))
				try {
					CParser p(line);
					if(p.Id("LAYOUT") && p.Char('('))
						r.GetAdd(p.ReadId()) = ff.GetName();
				}
				catch(CParser::Error) {}
		return r;
	}

	void UseLayoutFile(const String& lay)
	{
		if(!IsNull(lay) && FindIndex(file.layouts, lay) < 0)
			file.layouts.Add(lay);
	}

	void SetName(const String& from, const String& to)
	{
		if(IsName(to))
			Apply([&](Form& f) { Rename(f, from, to); }, to);
		else
			Refuse("A name consists of letters, digits and _.");
	}

	void Refuse(const char *why)
	{
		Exclamation(why);
		SyncProperties();
	}

	void SyncProperties()
	{
		props.Clear();
		Form *f = CurrentForm();
		if(!f)
			return;
		String id = selected;
		auto TypeName = [this](const String& s, Event<> change) {
			if(!IsType(s))
				return Refuse("That is not a class name.");
			change();
		};
		Vector<String> ctrls = Split("ParentCtrl;ArrayCtrl;Button;DocEdit;DropList;EditString;LineEdit;Option;TreeCtrl", ';');
		for(const String& s : custom)
			if(FindIndex(ctrls, s) < 0)
				ctrls.Add(s);
		if(FormDecor *d = FindDecor(*f, id)) {
			props.Name(id, [this, id](const String& s) { SetName(id, s); });
			auto Set = [this, id](Event<FormDecor&> change) {
				Apply([&](Form& f) { if(FormDecor *d = FindDecor(f, id)) change(*d); }, id);
			};
			if(d->kind == FormDecor::FRAME || d->kind == FormDecor::SPLITFRAME) {
				props.TypeEdit(d->type, ctrls, [Set, TypeName](const String& s) {
					TypeName(s, [&] { Set([&](FormDecor& d) { d.type = s; }); });
				});
				props.Choice("Side", d->side, Split("left;top;right;bottom", ';'),
				             [Set](const String& s) { Set([&](FormDecor& d) { d.side = s; }); });
				props.Text("Size", AsString(d->size), AsString(d->size), [this, Set](const String& s) {
					int n = ScanInt(s);
					if(IsNull(n) || n < 1 || n > 10000)
						return Refuse("Size is a number from 1 to 10000.");
					Set([&](FormDecor& d) { d.size = n; });
				});
			}
			else
				props.Type(d->kind == FormDecor::MENUBAR ? "MenuBar"
				           : d->kind == FormDecor::TOOLBAR ? "ToolBar"
				           : d->kind == FormDecor::STATUSBAR ? "StatusBar" : "Popup menu");
			if(d->kind == FormDecor::FRAME || d->kind == FormDecor::SPLITFRAME)
				props.Check("Resizable", d->kind == FormDecor::SPLITFRAME, [Set](bool b) {
					Set([&](FormDecor& d) { d.kind = b ? FormDecor::SPLITFRAME : FormDecor::FRAME; });
				});
			bool items = d->kind == FormDecor::MENUBAR || d->kind == FormDecor::TOOLBAR
			             || d->kind == FormDecor::POPUP;
			if(items)
				props.Command("Edit items...", [this, id] { Items(id); });
			if(d->kind == FormDecor::POPUP)
				props.Command("Show popup", [this, id] { ShowPopup(id); });
		}
		else
		if(FormNode *n = FindNode(*f, id)) {
			props.Name(id, [this, id](const String& s) { SetName(id, s); });
			auto Set = [this, id](Event<FormNode&> change) {
				Apply([&](Form& f) { if(FormNode *n = FindNode(f, id)) change(*n); }, id);
			};
			if(n->kind == FormNode::CTRL)
				props.TypeEdit(n->type, ctrls, [Set, TypeName](const String& s) {
					TypeName(s, [&] { Set([&](FormNode& n) { n.type = s; }); });
				});
			if(n->kind == FormNode::TABS)
				props.Type("TabCtrl");
			if(n->kind == FormNode::LAYOUT) {
				VectorMap<String, String> all = AllLayouts();
				props.TypeList(n->type, all.GetKeys(), [this, Set](const String& s) {
					String lay = AllLayouts().Get(s, String());
					Set([&](FormNode& n) { UseLayoutFile(lay); n.type = s; });
				});
				String type = n->type;
				props.Command("Edit layout...", [this, type] { EditLayout(type); });
			}
			if(n->kind == FormNode::SPLITTER) {
				props.Type("Splitter");
				props.Choice("Direction", n->vert ? "vert" : "horz", Split("horz;vert", ';'),
				             [Set](const String& s) { Set([&](FormNode& n) { n.vert = s == "vert"; }); });
				String pos;
				for(int i : n->pos)
					pos << (IsNull(pos) ? "" : ", ") << i;
				props.Text("Positions", pos, String(), [Set](const String& s) {
					Set([&](FormNode& n) {
						n.pos.Clear();
						for(const String& v : Split(s, ','))
							n.pos.Add(minmax(Nvl(ScanInt(v), 0), 0, 10000));
					});
				});
			}
			FormNode *up = FindParent(*f, id);
			bool page = up && up->kind == FormNode::TABS;
			if(page)
				props.Text("Tab title", n->tab, String(),
				           [Set](const String& s) { Set([&](FormNode& n) { n.tab = s; }); });
			if(page || n->kind == FormNode::TABS)
				props.Command("Add page", [this, id] { AddPage(id); });
			if(page) {
				props.Command("Move page left", [this, id] { Move(id, -1); });
				props.Command("Move page right", [this, id] { Move(id, 1); });
			}
		}
		else {
			auto Set = [this](Event<Form&> change) { Apply(change, String()); };
			props.Name(f->name, [this, Set](const String& s) {
				if(!IsName(s))
					return Refuse("A name consists of letters, digits and _.");
				Set([&](Form& f) { f.name = s; });
			});
			props.TypeList(f->base, Split("TopWindow;ParentCtrl;StaticRect", ';'), [Set](const String& s) {
				Set([&](Form& f) {
					f.base = s;
					if(s != "TopWindow") { // these only exist for a window
						f.title.Clear();
						f.sizeable = f.zoomable = false;
					}
				});
			});
			if(f->base == "TopWindow")
				props.Text("Title", f->title, String(),
				           [Set](const String& s) { Set([&](Form& f) { f.title = s; }); });
			auto Extent = [this, Set](bool horz) {
				return [this, Set, horz](const String& s) {
					int n = ScanInt(s);
					if(IsNull(n) || n < 1 || n > 10000)
						return Refuse("A size is a number from 1 to 10000.");
					Set([&](Form& f) {
						if(f.size.cx <= 0)
							f.size = Size(600, 400);
						(horz ? f.size.cx : f.size.cy) = n;
					});
				};
			};
			String cx = f->size.cx > 0 ? AsString(f->size.cx) : String();
			String cy = f->size.cy > 0 ? AsString(f->size.cy) : String();
			props.Text("Width", cx, cx, Extent(true));
			props.Text("Height", cy, cy, Extent(false));
			if(f->base == "TopWindow") {
				props.Check("Sizeable", f->sizeable, [Set](bool b) { Set([&](Form& f) { f.sizeable = b; }); });
				props.Check("Zoomable", f->zoomable, [Set](bool b) { Set([&](Form& f) { f.zoomable = b; }); });
			}
		}
	}

	// ---- bars, popups, tabs and handlers

	static void Collect(const Array<FormItem>& items, Index<String>& used)
	{
		for(const FormItem& m : items) {
			if(m.kind == FormItem::ITEM)
				used.FindAdd(m.action);
			Collect(m.sub, used);
		}
	}

	static Vector<String> UsedActions(const Array<FormItem>& items)
	{
		Index<String> used;
		Collect(items, used);
		return used.PickKeys();
	}

	void Items(const String& id)
	{
		String jump;
		Apply([&](Form& f) {
			if(FormDecor *d = FindDecor(f, id))
				EditItems(f, *d, jump);
		}, id);
		if(!jump.IsEmpty())
			GotoHandler(jump);
	}

	void Move(const String& id, int delta)
	{
		Apply([&](Form& f) {
			if(!MoveDecor(f, id, delta) && !MovePage(f, id, delta))
				MovePane(f, id, delta);
		}, id);
	}

	// adds a tab page to the tabs that are, or contain, the element
	void AddPage(const String& id)
	{
		Form *form = CurrentForm();
		if(!form)
			return;
		String name = UniqueName(*form, "panel");
		Apply([&](Form& f) {
			One<FormNode> n;
			n.Create();
			n->name = name;
			n->type = "ParentCtrl";
			InsertNode(f, id, AT_CENTER, pick(n));
		}, name);
	}

	void PopupItems(Bar& menu, const Array<FormItem>& items)
	{
		Form *f = CurrentForm();
		for(const FormItem& m : items)
			if(m.kind == FormItem::SEPARATOR)
				menu.Separator();
			else
			if(m.kind == FormItem::SUB)
				menu.Sub(m.text, [this, &m](Bar& menu) { PopupItems(menu, m.sub); });
			else
			if(const FormAction *a = f->FindAction(m.action)) {
				String action = a->name;
				menu.Add(a->text, ActionImage(a->image), [this, action] { GotoHandler(action); });
			}
	}

	// shows the popup menu as the application will; choosing opens the handler
	void ShowPopup(const String& id)
	{
		Form *f = CurrentForm();
		if(FormDecor *d = f ? FindDecor(*f, id) : NULL) {
			if(d->item.IsEmpty())
				Exclamation("This popup menu has no items yet.");
			else
				MenuBar::Execute([&](Bar& menu) { PopupItems(menu, d->item); });
		}
	}

	void GotoHandler(const String& action)
	{
		props.Flush();
		Form *f = CurrentForm();
		if(!f || !FormsGotoHandler)
			return;
		String form = f->name;
		Save(); // the handler needs the virtual method in the generated header
		if(SaveForms(file) != saved)
			return;
		Event<const String&, const String&, const String&> open = FormsGotoHandler;
		String path = filename;
		// opening another file destroys this designer, so do it from the top window
		GetTopCtrl()->PostCallback([open, path, form, action] { open(path, form, action); });
	}

	void Context(const String& name) override
	{
		Select(name);
		Form *f = CurrentForm();
		if(!f)
			return;
		FormDecor *d = FindDecor(*f, name);
		FormNode *n = FindNode(*f, name);
		FormNode *up = n ? FindParent(*f, name) : NULL;
		bool page = up && up->kind == FormNode::TABS;
		// the menu only picks a command; it runs when the menu is gone
		Event<> command;
		MenuBar::Execute([&](Bar& menu) {
			auto Add = [&](Bar& bar, const Image& img, const String& text, Event<> e) {
				bar.Add(text, img, [&command, e] { command = e; });
			};
			auto Handlers = [&](Bar& bar, const Vector<String>& actions) {
				for(const String& a : actions)
					Add(bar, IdeImg::Go_forward(), "Go to " + a, [this, a] { GotoHandler(a); });
			};
			if(d && (d->kind == FormDecor::MENUBAR || d->kind == FormDecor::TOOLBAR
			         || d->kind == FormDecor::POPUP)) {
				Add(menu, IdeImg::pencil(), "Edit items...", [this, name] { Items(name); });
				Handlers(menu, UsedActions(d->item));
				menu.Separator();
			}
			if(page || n && n->kind == FormNode::TABS)
				Add(menu, IdeImg::add(), "Add page", [this, name] { AddPage(name); });
			if(page) {
				Add(menu, CtrlImg::go_back(), "Move page left", [this, name] { Move(name, -1); });
				Add(menu, CtrlImg::go_forward(), "Move page right", [this, name] { Move(name, 1); });
			}
			if(n && n->kind == FormNode::LAYOUT) {
				String type = n->type;
				Add(menu, LayImg::Layout(), "Edit layout...", [this, type] { EditLayout(type); });
			}
			for(const FormDecor& q : f->decor)
				if(q.kind == FormDecor::POPUP) {
					String id = q.name;
					Add(menu, CtrlImg::menu_window(), "Show popup " + id, [this, id] { ShowPopup(id); });
				}
			if(!d && !n && f->action.GetCount())
				menu.Sub("Go to handler", IdeImg::Go_forward(), [&](Bar& bar) {
					for(const FormAction& a : f->action) {
						String id = a.name;
						Add(bar, IdeImg::Go_forward(), id, [this, id] { GotoHandler(id); });
					}
				});
			if(d || n)
				Add(menu, CtrlImg::remove(), "Delete", [this] { Delete(); });
		});
		if(command)
			command();
	}

	// ---- adding and moving

	String AskLayout()
	{
		VectorMap<String, String> all = AllLayouts();
		if(all.IsEmpty()) {
			Exclamation("There is no layout in the .lay files of this folder.");
			return Null;
		}
		TopWindow dlg;
		DropList list;
		Button ok, cancel;
		for(const String& s : all.GetKeys())
			list.Add(s);
		list.SetIndex(0);
		dlg.Title("Layout");
		dlg.Add(list.HSizePos(Zx(8), Zx(8)).TopPos(Zy(8), Zy(22)));
		dlg.Add(ok.SetLabel("OK").RightPos(Zx(84), Zx(72)).BottomPos(Zy(8), Zy(22)));
		dlg.Add(cancel.SetLabel("Cancel").RightPos(Zx(8), Zx(72)).BottomPos(Zy(8), Zy(22)));
		dlg.Acceptor(ok, IDOK).Rejector(cancel, IDCANCEL);
		dlg.SetRect(Size(Zx(240), Zy(80)));
		return dlg.Execute() == IDOK ? (String)~list : String();
	}

	static String Base(const String& tool)
	{
		return tool == "Panel" || tool == "Tabs" ? String("panel")
		     : tool == "Popup menu" ? String("popup")
		     : tool == "SplitterFrame" ? String("side")
		     : ToLower(tool);
	}

	static bool IsBarTool(const String& t)
	{
		return findarg(t, "Menubar", "Toolbar", "Statusbar", "Popup menu") >= 0;
	}

	static bool IsFrameTool(const String& t) { return t == "Frame" || t == "SplitterFrame"; }

	// Adds a new element made with a toolbox entry
	void AddTool(const String& tool, const String& target, int where, const String& side)
	{
		Form *form = CurrentForm();
		if(!form)
			return;
		String layout;
		if(tool == "Layout") {
			layout = AskLayout();
			if(IsNull(layout))
				return;
		}
		String lay = AllLayouts().Get(layout, String());
		String name = UniqueName(*form, Base(tool));
		Apply([&](Form& f) {
			if(IsBarTool(tool) || IsFrameTool(tool)) {
				int kind = tool == "Menubar" ? FormDecor::MENUBAR
				         : tool == "Toolbar" ? FormDecor::TOOLBAR
				         : tool == "Statusbar" ? FormDecor::STATUSBAR
				         : tool == "Popup menu" ? FormDecor::POPUP
				         : tool == "Frame" ? FormDecor::FRAME : FormDecor::SPLITFRAME;
				// the menubar is outermost, the toolbar comes right after it
				int at = kind == FormDecor::MENUBAR ? 0
				         : kind == FormDecor::TOOLBAR
				           ? int(f.decor.GetCount() && f.decor[0].kind == FormDecor::MENUBAR)
				         : f.decor.GetCount();
				FormDecor& d = f.decor.Insert(at);
				d.name = name;
				d.kind = kind;
				if(IsFrameTool(tool)) {
					d.side = side;
					d.type = "ParentCtrl";
					d.size = 150;
				}
				if(kind == FormDecor::MENUBAR) {
					FormItem& m = d.item.Add();
					m.kind = FormItem::SUB;
					m.text = "&File";
				}
				return;
			}
			One<FormNode> n;
			n.Create();
			n->name = name;
			n->type = tool == "Panel" || tool == "Tabs" ? String("ParentCtrl") : tool;
			if(tool == "Layout") {
				n->kind = FormNode::LAYOUT;
				n->type = layout;
				UseLayoutFile(lay);
			}
			if(tool == "Tabs" && !f.content) {
				One<FormNode> tabs;
				tabs.Create();
				tabs->kind = FormNode::TABS;
				tabs->name = UniqueName(f, "tabs", ~n);
				n->tab = n->name;
				tabs->child.Add(pick(n));
				f.content = pick(tabs);
				return;
			}
			InsertNode(f, target, tool == "Tabs" ? AT_CENTER : where, pick(n));
		}, name);
	}

	// Which edge of r is near p; AT_CENTER if none
	static int Zone(const Rect& r, Point p)
	{
		double dx = double(p.x - r.left) / max(r.Width(), 1);
		double dy = double(p.y - r.top) / max(r.Height(), 1);
		double d[] = { dx, 1 - dx, dy, 1 - dy };
		static const int zone[] = { AT_LEFT, AT_RIGHT, AT_TOP, AT_BOTTOM };
		int best = 0;
		for(int i = 1; i < 4; i++)
			if(d[i] < d[best])
				best = i;
		return d[best] < 0.25 ? zone[best] : AT_CENTER;
	}

	static Rect ZoneRect(Rect r, int zone)
	{
		switch(zone) {
		case AT_LEFT:   r.right = r.left + r.Width() / 3; break;
		case AT_RIGHT:  r.left = r.right - r.Width() / 3; break;
		case AT_TOP:    r.bottom = r.top + r.Height() / 3; break;
		case AT_BOTTOM: r.top = r.bottom - r.Height() / 3; break;
		}
		return r;
	}

	Rect Drop(Point p, bool paste) override
	{
		Form *f = CurrentForm();
		if(!f)
			return Null;
		Rect all(canvas.glass.GetSize());
		if(IsNull(dragelement) && IsBarTool(dragtool)) {
			String tool = dragtool;
			if(paste)
				PostCallback([this, tool] { AddTool(tool, String(), AT_CENTER, String()); });
			return all;
		}
		if(IsNull(dragelement) && IsFrameTool(dragtool)) {
			double dx = double(p.x) / max(all.right, 1), dy = double(p.y) / max(all.bottom, 1);
			double d[] = { dx, dy, 1 - dx, 1 - dy };
			int best = 0;
			for(int i = 1; i < 4; i++)
				if(d[i] < d[best])
					best = i;
			static const char *side[] = { "left", "top", "right", "bottom" };
			static const int zone[] = { AT_LEFT, AT_TOP, AT_RIGHT, AT_BOTTOM };
			String tool = dragtool, s = side[best];
			if(paste)
				PostCallback([this, tool, s] { AddTool(tool, String(), AT_CENTER, s); });
			return ZoneRect(all, zone[best]);
		}
		// controls and layouts go next to or onto an element of the content
		String target = canvas.glass.Hit(p);
		if(!FindNode(*f, target))
			target = f->content ? f->content->name : String();
		Ctrl *c = canvas.view.Find(target);
		Rect r = c ? canvas.glass.RectOf(c) : all;
		int where = Zone(r, p);
		if(paste) {
			String tool = dragtool, element = dragelement;
			PostCallback([this, tool, element, target, where] {
				if(IsNull(element))
					AddTool(tool, target, where, String());
				else
					Apply([&](Form& f) { MoveNode(f, element, target, where); }, element);
			});
		}
		return ZoneRect(r, where);
	}

	void DragTool()
	{
		if(!toolbox.list.IsCursor())
			return;
		dragtool = (String)toolbox.list.GetKey();
		dragelement.Clear();
		toolbox.list.DoDragAndDrop(sDnD, Image(), DND_COPY);
		canvas.glass.DragLeave();
	}

	void StartMove() override
	{
		Form *f = CurrentForm();
		if(!f || !FindNode(*f, selected))
			return;
		dragelement = selected;
		dragtool.Clear();
		canvas.glass.DoDragAndDrop(sDnD, Image(), DND_COPY);
		canvas.glass.DragLeave();
	}

	// Double click in the toolbox: add at the selection
	void UseTool()
	{
		Form *f = CurrentForm();
		if(!f || !toolbox.list.IsCursor())
			return;
		String tool = (String)toolbox.list.GetKey();
		String target = FindNode(*f, selected) ? selected
		                : f->content ? f->content->name : String();
		AddTool(tool, target, AT_BOTTOM, "left");
	}

	void SplitterMoved(const String& name, const Vector<int>& pos) override
	{
		Apply([&](Form& f) {
			if(FormNode *n = FindNode(f, name))
				n->pos = clone(pos);
		}, name);
	}

	void EditLayout(const String& layout)
	{
		String lay = AllLayouts().Get(layout, String());
		if(IsNull(lay) || !FormsEditLayout)
			return;
		Event<const String&, const String&> open = FormsEditLayout;
		String path = AppendFileName(GetFileFolder(filename), lay);
		// opening the file destroys this designer, so do it from the top window
		Ctrl *top = GetTopCtrl();
		top->PostCallback([open, path, layout] { open(path, layout); });
	}

	void Activate(const String& name) override
	{
		Form *f = CurrentForm();
		if(!f)
			return;
		if(FormDecor *d = FindDecor(*f, name)) {
			if(d->kind == FormDecor::MENUBAR || d->kind == FormDecor::TOOLBAR)
				Items(name);
		}
		else
		if(FormNode *n = FindNode(*f, name))
			if(n->kind == FormNode::LAYOUT)
				EditLayout(n->type);
	}

	// ---- commands

	bool CanDelete()
	{
		Form *f = CurrentForm();
		return f && (FindNode(*f, selected) || FindDecor(*f, selected));
	}

	void Delete()
	{
		String id = selected;
		if(CanDelete())
			Apply([&](Form& f) { RemoveElement(f, id); }, String());
	}

	void DesignKey(dword key) override
	{
		if(key == K_DELETE)
			PostCallback([this] { Delete(); });
	}

	void Actions()
	{
		String jump;
		Apply([&](Form& f) { EditActions(f, jump); }, selected);
		if(!jump.IsEmpty())
			GotoHandler(jump);
	}

	void AddForm()
	{
		String name;
		for(int i = 1;; i++) {
			name = FormName(filename);
			if(i > 1)
				name << i;
			bool used = false;
			for(const Form& f : file.form)
				used |= f.name == name;
			if(!used)
				break;
		}
		if(broken || !KeepGoing())
			return;
		String before = SaveForms(file);
		Form& f = file.form.Add();
		f.name = name;
		f.title = name;
		f.size = Size(600, 400);
		undo.Add(before);
		redo.Clear();
		current = file.form.GetCount() - 1;
		selected.Clear();
		canvas.view.Clear();
		Rebuild();
	}

	void RemoveForm()
	{
		if(!CurrentForm() || file.form.GetCount() < 2 || !KeepGoing())
			return;
		undo.Add(SaveForms(file));
		redo.Clear();
		canvas.view.Clear();
		file.form.Remove(current);
		current = 0;
		selected.Clear();
		Rebuild();
	}

	void Preview()
	{
		props.Flush();
		if(Form *f = CurrentForm())
			ShowFormPreview(*f, layouts);
	}

	void Reload()
	{
		if(!broken && SaveForms(file) != saved && !PromptYesNo("Discard the changes that are not saved?"))
			return;
		Load();
	}

	// shown in the toolbar (the text is the hint there) and in the Edit menu
	void Commands(Bar& menu)
	{
		bool ok = !broken;
		menu.Add(ok, "Preview", IdeImg::execute(), [this] { Preview(); });
		menu.Separator();
		menu.Add(ok && undo.GetCount(), "Undo", CtrlImg::undo(), [this] { UndoRedo(undo, redo); });
		menu.Add(ok && redo.GetCount(), "Redo", CtrlImg::redo(), [this] { UndoRedo(redo, undo); });
		menu.Add(CanDelete(), "Delete", CtrlImg::remove(), [this] { Delete(); });
		menu.Separator();
		menu.Add(ok, "Actions...", LayImg::Members(), [this] { Actions(); });
		menu.Separator();
		menu.Add(ok, "New form", CtrlImg::new_doc(), [this] { AddForm(); });
		menu.Add(ok && file.form.GetCount() > 1, "Remove form", LayImg::Remove(), [this] { RemoveForm(); });
		menu.Separator();
		menu.Add("Reload", CtrlImg::open(), [this] { Reload(); });
	}

	void SyncBar()                           { bar.Set([this](Bar& menu) { Commands(menu); }); }

	bool HotKey(dword key) override
	{
		if(key == K_CTRL_Z) {
			UndoRedo(undo, redo);
			return true;
		}
		if(key == K_SHIFT_CTRL_Z) {
			UndoRedo(redo, undo);
			return true;
		}
		return ParentCtrl::HotKey(key);
	}

	void Load()
	{
		canvas.view.Clear();
		canvas.error.Clear();
		custom.Clear();
		if(FormsCustomCtrls)
			FormsCustomCtrls(custom);
		toolbox.list.Fill(custom);
		undo.Clear();
		redo.Clear();
		current = 0;
		selected.Clear();
		broken = false;
		String text = LoadFile(filename);
		comments = HasComments(text);
		try {
			if(TrimBoth(text).IsEmpty()) { // a new file starts with one window
				saved.Clear();
				String name = FormName(filename);
				ParseForms(file, "forms 1;\nform " + name + " : TopWindow {\n title \"" + name
				                 + "\";\n size 600, 400;\n sizeable;\n}\n", filename);
			}
			else {
				ParseForms(file, text, filename);
				saved = SaveForms(file);
			}
			layouts.Load(file, filename);
			CheckLayouts(file, filename);
		}
		catch(CParser::Error& e) {
			file.form.Clear();
			broken = true;
			canvas.error = e + "\n\nUse \"Edit as text\" to correct the file.";
		}
		Rebuild();
	}

	FormsDesigner()
	{
		AddFrame(bar);
		Add(split.SizePos());
		SetupTitle(treetitle, "Structure");
		treebox.Add(treetitle.HSizePos(Zx(4), 0).TopPos(0, TitleCy()));
		treebox.Add(tree.HSizePos().VSizePos(TitleCy(), 0));
		leftsplit.Vert(toolbox, treebox);
		leftsplit.SetPos(4500);
		split.Horz();
		SetupTitle(proptitle, "Properties");
		propbox.Add(proptitle.HSizePos(Zx(4), 0).TopPos(0, TitleCy()));
		propbox.Add(props.HSizePos().VSizePos(TitleCy(), 0));
		SetupTitle(handlertitle, "Handlers");
		handlerbox.Add(handlertitle.HSizePos(Zx(4), 0).TopPos(0, TitleCy()));
		handlerbox.Add(handlers.HSizePos().VSizePos(TitleCy(), 0));
		rightsplit.Vert(propbox, handlerbox);
		rightsplit.SetPos(6500);
		rightsplit.AddFrame(LeftSeparatorFrame()); // divides the properties from the form
		split << leftsplit << canvas << rightsplit;
		// SetPos is limited by the neighbouring bar, hence twice
		split.SetPos(2000, 0);
		split.SetPos(7600, 1);
		split.SetPos(2000, 0);
		canvas.glass.owner = this;
		tree.WhenSel = [this] { TreeSelected(); };
		tree.WhenBar = [this](Bar& menu) { TreeMenu(menu); };
		handlers.WhenGoto = [this](const String& action) { GotoHandler(action); };
		toolbox.list.WhenDrag = [this] { DragTool(); };
		toolbox.list.WhenLeftDouble = [this] { UseTool(); };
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
		if(!IsFormsFile(path))
			return NULL;
		One<FormsDesigner> d;
		d.Create();
		d->filename = path;
		d->Load();
		return d.Detach(); // TheIDE takes ownership
	}
};

}

}

void RegisterFormsDesigner()
{
	RegisterIdeModule(Upp::Single<Upp::FormsDesignerModule>());
}
