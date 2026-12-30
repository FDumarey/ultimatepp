#include "FormsDesigner.h"

namespace Upp {

namespace {

// Items of a menu or toolbar as a tree; the key of a node is its action name,
// or "-" for a separator and "+" for a submenu
struct ItemsDialog : TopWindow {
	const Form& form;
	bool        menu;
	TreeCtrl    tree;
	DropList    action;
	String      jump;
	Button      go;
	EditString  title;
	Label       lt;
	Button      add, addsub, addsep, remove, up, down, ok, cancel;

	int Insert(int parent, const String& key, const String& text)
	{
		return tree.Add(parent, Image(), key,
		                key == "+" ? text : key == "-" ? String("----------") : key);
	}

	void Fill(int parent, const Array<FormItem>& items)
	{
		for(const FormItem& m : items)
			if(m.kind == FormItem::SUB) {
				int id = Insert(parent, "+", m.text);
				Fill(id, m.sub);
				tree.Open(id);
			}
			else
				Insert(parent, m.kind == FormItem::SEPARATOR ? String("-") : m.action, String());
	}

	void Read(int parent, Array<FormItem>& items)
	{
		for(int i = 0; i < tree.GetChildCount(parent); i++) {
			int id = tree.GetChild(parent, i);
			String key = (String)tree.Get(id);
			FormItem& m = items.Add();
			if(key == "-")
				m.kind = FormItem::SEPARATOR;
			else
			if(key == "+") {
				m.kind = FormItem::SUB;
				m.text = (String)tree.GetValue(id);
				Read(id, m.sub);
			}
			else
				m.action = key;
		}
	}

	bool IsSub(int id) const { return id == 0 || (String)tree.Get(id) == "+"; }

	// new items go into the selected submenu, or after the selected item
	void AddItem(const String& key, const String& text)
	{
		int at = tree.IsCursor() ? tree.GetCursor() : 0;
		int id;
		if(IsSub(at))
			id = Insert(at, key, text);
		else {
			int parent = tree.GetParent(at);
			int i = tree.GetChildIndex(parent, at);
			id = tree.Insert(parent, i + 1, Image(), key,
			                 key == "+" ? text : key == "-" ? String("----------") : key);
		}
		tree.Open(tree.GetParent(id));
		tree.SetCursor(id);
	}

	void Move(int delta)
	{
		if(!tree.IsCursor() || tree.GetCursor() == 0)
			return;
		int id = tree.GetCursor();
		int parent = tree.GetParent(id);
		int i = tree.GetChildIndex(parent, id) + delta;
		if(i < 0 || i >= tree.GetChildCount(parent))
			return;
		tree.SwapChildren(parent, i - delta, i);
		tree.SetCursor(id);
	}

	ItemsDialog(const Form& form, const FormDecor& bar)
	:	form(form), menu(bar.kind != FormDecor::TOOLBAR)
	{
		Title("Items of " + bar.name);
		int cy = EditField::GetStdHeight() + Zy(4);
		int y = Zy(6);
		auto Put = [&](Ctrl& c) {
			Add(c.RightPos(Zx(6), Zx(150)).TopPos(y, cy));
			y += cy + Zy(4);
		};
		Add(tree.HSizePos(Zx(6), Zx(164)).VSizePos(Zy(6), Zy(6)));
		for(const FormAction& a : form.action)
			action.Add(a.name, a.name + "  " + a.text);
		if(action.GetCount())
			action.SetIndex(0);
		Put(action);
		Put(add.SetLabel("Add item"));
		Put(addsep.SetLabel("Add separator"));
		if(menu) {
			Put(lt.SetLabel("Submenu title"));
			Put(title);
			Put(addsub.SetLabel("Add submenu"));
		}
		Put(up.SetLabel("Up"));
		Put(down.SetLabel("Down"));
		Put(remove.SetLabel("Remove"));
		Put(go.SetLabel("Go to handler"));
		Add(ok.SetLabel("OK").RightPos(Zx(84), Zx(72)).BottomPos(Zy(6), cy));
		Add(cancel.SetLabel("Cancel").RightPos(Zx(6), Zx(72)).BottomPos(Zy(6), cy));
		Acceptor(ok, IDOK);
		Rejector(cancel, IDCANCEL);

		// closes the dialog and shows the handler of the selected item
		auto Jump = [this] {
			if(!tree.IsCursor() || !tree.GetCursor())
				return;
			String key = (String)tree.Get(tree.GetCursor());
			if(key != "+" && key != "-") {
				jump = key;
				Break(IDOK);
			}
		};
		go << Jump;
		tree.WhenLeftDouble = Jump;

		tree.SetRoot(Image(), String("+"), bar.name);
		Fill(0, bar.item);
		tree.Open(0);
		tree.SetCursor(0);

		add << [this] {
			if(action.GetCount())
				AddItem((String)~action, String());
			else
				Exclamation("Create an action first (\"Actions\" in the designer).");
		};
		addsep << [this] { AddItem("-", String()); };
		addsub << [this] { AddItem("+", Nvl((String)~title, "Menu")); };
		remove << [this] {
			if(tree.IsCursor() && tree.GetCursor())
				tree.Remove(tree.GetCursor());
		};
		up << [this] { Move(-1); };
		down << [this] { Move(1); };
		// typing a title renames the selected submenu
		tree.WhenSel = [this] {
			if(tree.IsCursor() && tree.GetCursor() && IsSub(tree.GetCursor()))
				title <<= tree.GetValue(tree.GetCursor());
		};
		title << [this] {
			if(tree.IsCursor() && tree.GetCursor() && IsSub(tree.GetCursor()))
				tree.Set(tree.GetCursor(), String("+"), ~title);
		};
		SetRect(Size(Zx(420), Zy(320)));
		Sizeable();
	}
};

struct ActionsDialog : TopWindow {
	ArrayCtrl  list;
	EditString name, text, image, key, help;
	Label      l[5];
	Button     add, remove, go, ok, cancel;
	String     jump;
	bool       loading = false;

	enum { NAME, TEXT, IMAGE, KEY, HELP, ORIGINAL };

	void Load()
	{
		loading = true;
		EditString *e[] = { &name, &text, &image, &key, &help };
		for(int i = 0; i < 5; i++) {
			e[i]->Enable(list.IsCursor());
			*e[i] <<= list.IsCursor() ? list.Get(i) : Value();
		}
		loading = false;
	}

	void Store(int column, const Value& v)
	{
		if(!loading && list.IsCursor())
			list.Set(column, v);
	}

	ActionsDialog(const Form& form)
	{
		Title("Actions");
		list.AddColumn("Handler", 20);
		list.AddColumn("Text", 20);
		list.AddColumn("Image", 20);
		list.AddColumn("Key", 12);
		list.AddColumn("Help", 20);
		list.AddColumn("Original").HeaderTab().Hide();
		for(const FormAction& a : form.action) {
			list.Add(a.name, a.text, a.image, a.key, a.help, a.name);
		}
		int cy = EditField::GetStdHeight() + Zy(4);
		Add(list.HSizePos(Zx(6), Zx(6)).VSizePos(Zy(6), 7 * (cy + Zy(4)) + Zy(6)));
		EditString *e[] = { &name, &text, &image, &key, &help };
		static const char *label[] = { "Handler", "Text", "Image", "Key", "Help" };
		for(int i = 0; i < 5; i++) {
			int bottom = (6 - i) * (cy + Zy(4)) + Zy(6);
			Add(l[i].SetLabel(label[i]).LeftPos(Zx(6), Zx(60)).BottomPos(bottom, cy));
			Add(e[i]->HSizePos(Zx(70), Zx(6)).BottomPos(bottom, cy));
			*e[i] << [this, i, c = e[i]] { Store(i, ~*c); };
		}
		image.NullText("for example CtrlImg::open");
		key.NullText("for example K_CTRL_O");
		Add(add.SetLabel("New").LeftPos(Zx(6), Zx(72)).BottomPos(Zy(6), cy));
		Add(remove.SetLabel("Remove").LeftPos(Zx(84), Zx(72)).BottomPos(Zy(6), cy));
		Add(ok.SetLabel("OK").RightPos(Zx(84), Zx(72)).BottomPos(Zy(6), cy));
		Add(cancel.SetLabel("Cancel").RightPos(Zx(6), Zx(72)).BottomPos(Zy(6), cy));
		Acceptor(ok, IDOK);
		Rejector(cancel, IDCANCEL);
		Add(go.SetLabel("Go to handler").LeftPos(Zx(162), Zx(100)).BottomPos(Zy(6), cy));
		go << [this] {
			if(list.IsCursor()) {
				jump = (String)list.Get(NAME);
				Break(IDOK);
			}
		};
		list.WhenCursor = [this] { Load(); };
		add << [this, &form] {
			int n = list.GetCount() + 1;
			String id;
			for(;; n++) {
				id = "OnAction" + AsString(n);
				if(list.Find(id) < 0)
					break;
			}
			list.Add(id, "Action " + AsString(n), Value(), Value(), Value(), Value());
			list.GoEnd();
			name.SetFocus();
		};
		remove << [this] {
			if(list.IsCursor())
				list.Remove(list.GetCursor());
			Load();
		};
		if(list.GetCount())
			list.GoBegin();
		Load();
		SetRect(Size(Zx(560), Zy(400)));
		Sizeable();
	}
};

// Applies renames and removals of actions to menu items
void UpdateItems(Array<FormItem>& items, const VectorMap<String, String>& renamed,
                 const Index<String>& removed)
{
	for(int i = items.GetCount() - 1; i >= 0; i--) {
		FormItem& m = items[i];
		if(m.kind == FormItem::SUB)
			UpdateItems(m.sub, renamed, removed);
		if(m.kind != FormItem::ITEM)
			continue;
		if(removed.Find(m.action) >= 0)
			items.Remove(i);
		else
			m.action = renamed.Get(m.action, m.action);
	}
}

}

bool EditItems(const Form& form, FormDecor& bar, String& jump)
{
	ItemsDialog dlg(form, bar);
	if(dlg.Execute() != IDOK)
		return false;
	bar.item.Clear();
	dlg.Read(0, bar.item);
	jump = dlg.jump;
	return true;
}

bool EditActions(Form& form, String& jump)
{
	ActionsDialog dlg(form);
	if(dlg.Execute() != IDOK)
		return false;
	VectorMap<String, String> renamed;
	Index<String> removed;
	for(const FormAction& a : form.action)
		removed.Add(a.name);
	Array<FormAction> result;
	for(int i = 0; i < dlg.list.GetCount(); i++) {
		auto Get = [&](int c) { Value v = dlg.list.Get(i, c); return IsNull(v) ? String() : (String)v; };
		FormAction& a = result.Add();
		a.name = Get(ActionsDialog::NAME);
		a.text = Get(ActionsDialog::TEXT);
		a.image = Get(ActionsDialog::IMAGE);
		a.key = Get(ActionsDialog::KEY);
		a.help = Get(ActionsDialog::HELP);
		String original = Get(ActionsDialog::ORIGINAL);
		if(!IsNull(original)) {
			removed.RemoveKey(original);
			renamed.Add(original, a.name);
		}
	}
	form.action = pick(result);
	jump = dlg.jump;
	for(FormDecor& d : form.decor)
		UpdateItems(d.item, renamed, removed);
	return true;
}

}
