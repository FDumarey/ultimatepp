#include "FormsDesigner.h"

namespace Upp {

namespace {

// Margin around the type and name fields, as in the layout designer
struct HeadFrame : CtrlFrame {
	void FrameLayout(Rect& r) override                 { r.bottom -= 4; r.left += 2; r.right -= 2; }
	void FramePaint(Draw& w, const Rect& r) override   { w.DrawRect(r, SColorFace()); }
	void FrameAddSize(Size& sz) override               { sz.cy += 4; sz.cx += 4; }
};

}

bool PropertyPanel::Editor::Key(dword key, int count)
{
	if(key == K_ENTER) {
		Commit();
		return true;
	}
	return EditString::Key(key, count);
}

void PropertyPanel::Editor::LostFocus()
{
	EditString::LostFocus();
	Commit();
}

bool PropertyPanel::Editor::Pending()
{
	return set && (String)~*this != original;
}

void PropertyPanel::Editor::Load(const String& value, Event<const String&> set_)
{
	original = value;
	set = set_;
	*this <<= value;
}

// The change is posted, as applying it rebuilds the panel
void PropertyPanel::Editor::Commit()
{
	if(panel->clearing || !Pending())
		return;
	String value = (String)~*this;
	original = value;
	Event<const String&> apply = set;
	panel->PostCallback([apply, value] { apply(value); });
}

void PropertyPanel::Flush()
{
	Vector<Editor *> editor;
	editor.Add(&name);
	editor.Add(&typeedit);
	for(ItemProperty& r : row)
		if(TextRow *t = dynamic_cast<TextRow *>(&r))
			editor.Add(&t->Get());
	for(Editor *e : editor)
		if(e->Pending()) {
			String value = (String)~*e;
			e->original = value;
			Event<const String&> apply = e->set;
			apply(value); // may rebuild the panel
			return;
		}
}

PropertyPanel::PropertyPanel()
{
	name.panel = typeedit.panel = this;
	head.Height(EditField::GetStdHeight() + 4);
	head.Horz(typebox, name);
	head.SetFrame(Single<HeadFrame>());
	typebox.Add(typelist.SizePos());
	typebox.Add(typeedit.SizePos());
	typeedit.WhenSelect << [this] { typeedit.Commit(); };
	typelist << [this] {
		String value = (String)~typelist;
		Event<const String&> apply = typeset;
		if(apply)
			PostCallback([apply, value] { apply(value); });
	};
	AddFrame(head);
	AddFrame(ThinInsetFrame());
	AfterCreate();
	Clear();
}

void PropertyPanel::Clear()
{
	clearing = true;
	PropertyPane::Clear();
	row.Clear();
	Name(String(), Null);
	Type(String());
	clearing = false;
}

void PropertyPanel::Name(const String& s, Event<const String&> set)
{
	name.Load(s, set);
	name.Enable((bool)set);
}

void PropertyPanel::ShowType(bool list)
{
	typelist.Show(list);
	typeedit.Show(!list);
}

void PropertyPanel::Type(const String& type)
{
	typeedit.Load(type, Null);
	typeedit.Disable();
	ShowType(false);
}

void PropertyPanel::TypeList(const String& type, const Vector<String>& types,
                             Event<const String&> set)
{
	typeedit.Load(String(), Null);
	typelist.Clear();
	for(const String& s : types)
		typelist.Add(s);
	if(typelist.FindKey(type) < 0)
		typelist.Add(type);
	typelist <<= type;
	typeset = set;
	ShowType(true);
}

void PropertyPanel::TypeEdit(const String& type, const Vector<String>& suggested,
                             Event<const String&> set)
{
	typeedit.ClearList();
	for(const String& s : suggested)
		typeedit.AddList(s);
	typeedit.Load(type, set);
	typeedit.Enable();
	ShowType(false);
}

template <class T>
T& PropertyPanel::Row(const char *label, const Value& defval)
{
	T& r = row.Create<T>();
	r.name = label;
	r.defval = defval;
	return r;
}

void PropertyPanel::Text(const char *label, const String& value, const String& defval,
                         Event<const String&> set)
{
	TextRow& r = Row<TextRow>(label, defval);
	r.Get().panel = this;
	r.Get().Load(value, set);
	Add(r);
}

void PropertyPanel::Choice(const char *label, const String& value, const Vector<String>& choices,
                           Event<const String&> set)
{
	ChoiceRow& r = Row<ChoiceRow>(label, value);
	DropList& d = r.Get();
	for(const String& s : choices)
		d.Add(s);
	if(d.FindKey(value) < 0)
		d.Add(value);
	d <<= value;
	d.WhenAction = [this, &d, set] {
		String v = (String)~d;
		PostCallback([set, v] { set(v); });
	};
	Add(r);
}

void PropertyPanel::Check(const char *label, bool value, Event<bool> set)
{
	CheckRow& r = Row<CheckRow>(label, 0);
	Option& o = r.Get();
	o <<= (int)value;
	o.WhenAction = [this, &o, set] {
		bool v = (int)~o;
		PostCallback([set, v] { set(v); });
	};
	Add(r);
}

void PropertyPanel::Command(const char *label, Event<> action)
{
	CommandRow& r = Row<CommandRow>("", Value());
	r.button.SetLabel(label);
	r.button << [this, action] {
		Event<> a = action;
		PostCallback([a] { a(); });
	};
	Add(r);
}

HandlerPanel::HandlerPanel()
{
	AddFrame(ThinInsetFrame());
	AfterCreate();
}

HandlerPanel::Line::Line()
{
	defval = 0;
	button.SetLabel("...");
	Add(button.RightPos(Zx(2), Zx(24)).VSizePos(1, 2));
}

void HandlerPanel::Set(const Vector<String>& action, const Vector<bool>& exists)
{
	Clear();
	line.Clear();
	for(int i = 0; i < action.GetCount(); i++) {
		Line& l = line.Create<Line>();
		String a = action[i];
		l.name = a;
		l.exists = i < exists.GetCount() && exists[i];
		l.button.Tip(l.exists ? "Go to the code" : "Create the code and go to it");
		// posted: going to the code can rebuild this list
		l.button << [this, a] { PostCallback([this, a] { WhenGoto(a); }); };
		Add(l);
	}
}

}
