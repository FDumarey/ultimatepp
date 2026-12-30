#include "FormsDesigner.h"

namespace Upp {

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

// The change is posted, as applying it rebuilds the panel
void PropertyPanel::Editor::Commit()
{
	String value = (String)~*this;
	if(panel->clearing || value == original)
		return;
	original = value;
	Event<const String&> apply = set;
	panel->PostCallback([apply, value] { apply(value); });
}

void PropertyPanel::Flush()
{
	for(Ctrl& c : item)
		if(Editor *e = dynamic_cast<Editor *>(&c)) {
			String value = (String)~*e;
			if(value != e->original) {
				e->original = value;
				Event<const String&> apply = e->set;
				apply(value); // may rebuild the panel
				return;
			}
		}
}

void PropertyPanel::Clear()
{
	clearing = true;
	item.Clear();
	y = Zy(4);
	clearing = false;
}

template <class T>
T& PropertyPanel::Place(const char *label)
{
	int cy = EditField::GetStdHeight();
	if(label) {
		Label& l = static_cast<Label&>(item.Add(new Label));
		l.SetLabel(label);
		Add(l.LeftPos(Zx(4), Zx(70)).TopPos(y, cy));
	}
	T& t = static_cast<T&>(item.Add(new T));
	Add(t.HSizePos(label ? Zx(76) : Zx(4), Zx(4)).TopPos(y, cy));
	y += cy + Zy(4);
	return t;
}

void PropertyPanel::Text(const char *label, const String& value, Event<const String&> set)
{
	Editor& e = Place<Editor>(label);
	e.panel = this;
	e.original = value;
	e.set = set;
	e <<= value;
}

void PropertyPanel::Choice(const char *label, const String& value, const Vector<String>& choices,
                           Event<const String&> set)
{
	DropList& d = Place<DropList>(label);
	for(const String& s : choices)
		d.Add(s);
	if(d.FindKey(value) < 0)
		d.Add(value);
	d <<= value;
	d << [this, &d, set] {
		String v = (String)~d;
		PostCallback([set, v] { set(v); });
	};
}

void PropertyPanel::Check(const char *label, bool value, Event<bool> set)
{
	Option& o = Place<Option>(NULL);
	o.SetLabel(label);
	o <<= (int)value;
	o << [this, &o, set] {
		bool v = (int)~o;
		PostCallback([set, v] { set(v); });
	};
}

void PropertyPanel::Command(const char *label, Event<> action)
{
	Button& b = Place<Button>(NULL);
	b.SetLabel(label);
	b << [this, action] {
		Event<> a = action;
		PostCallback([a] { a(); });
	};
}

}
