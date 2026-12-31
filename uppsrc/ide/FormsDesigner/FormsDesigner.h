#ifndef _ide_FormsDesigner_FormsDesigner_h_
#define _ide_FormsDesigner_FormsDesigner_h_

#include <ide/Common/Common.h>
#include <ide/LayDes/LayDes.h>
#include <ide/FormDes/FormDes.h>

namespace Upp {

// Layouts of all .lay files referenced by a .forms file
struct FormLayouts {
	Array<LayoutData> layout;

	void Load(const FormFile& f, const String& forms_path);
	LayoutData *Find(const String& name);
};

// A form built from the model with real widgets
class FormView : public ParentCtrl {
public:
	// The model and the layouts must outlive the view
	void  Build(const Form& form, FormLayouts& layouts);
	void  Clear();

	const VectorMap<String, Ctrl *>& Named() const   { return named; }
	// the shown menus must not take keys such as Ctrl+S away from the IDE
	bool HotKey(dword) override                      { return false; }
	// Widget for a named element, NULL if it has none (popup, action)
	Ctrl *Find(const String& name) const;
	// Switches tabs so that the named element can be seen
	void  Reveal(const String& name);

	~FormView()                                      { Clear(); }

private:
	const Form        *form = NULL;
	FormLayouts       *layouts = NULL;

	Array<Ctrl>                      owned;
	Array<SplitterFrame>             splitframes;
	Array<LayoutItem>                usc; // controls drawn from their .usc description
	VectorMap<String, Ctrl *>        named;
	VectorMap<String, String>        parent; // element -> containing splitter or tabs
	VectorMap<String, Tuple<TabCtrl *, int>> tabbed; // pages of the tabs

	template <class T> T& Make()                     { return owned.Create<T>(); }

	Ctrl& MakeCtrl(const String& type, const String& name);
	Ctrl& MakeLayout(LayoutData& l, int depth);
	Ctrl& MakeNode(const FormNode& n);
	void  Items(Bar& bar, const Array<FormItem>& items);
};

void ShowFormPreview(const Form& form, FormLayouts& layouts);

// Dialogs; return false when cancelled. "jump" receives the action whose handler
// the user asked to see.
bool EditItems(const Form& form, FormDecor& bar, String& jump);
bool EditActions(Form& form, String& jump);

// Properties of the selected element, built like those of the layout designer:
// type and name on top, one row for each property below
class PropertyPanel : public PropertyPane {
public:
	void Clear();
	// Type and name of the element; an empty event makes the field read only
	void Name(const String& name, Event<const String&> set);
	void Type(const String& type);
	void TypeList(const String& type, const Vector<String>& types, Event<const String&> set);
	void TypeEdit(const String& type, const Vector<String>& suggested, Event<const String&> set);
	// A value different from "defval" shows its label in bold
	void Text(const char *label, const String& value, const String& defval,
	          Event<const String&> set);
	void Choice(const char *label, const String& value, const Vector<String>& choices,
	            Event<const String&> set);
	void Check(const char *label, bool value, Event<bool> set);
	void Command(const char *label, Event<> action);
	// Applies a text that is typed but not yet confirmed
	void Flush();

	PropertyPanel();

private:
	struct Editor : EditString {
		PropertyPanel      *panel = NULL;
		String              original;
		Event<const String&> set;

		bool Key(dword key, int count) override;
		void LostFocus() override;
		void Commit();
		bool Pending();
		void Load(const String& value, Event<const String&> set);
	};

	struct TextRow : EditorProperty<Editor> {
		Editor& Get()                            { return editor; }
	};

	struct ChoiceRow : EditorProperty<DropList> {
		DropList& Get()                          { return editor; }
	};

	struct CheckRow : EditorProperty<Option> {
		Option& Get()                            { return editor; }
		CheckRow()                               { editor.TopPos(3); }
	};

	struct CommandRow : ItemProperty {
		Button button;
		CommandRow()                             { Add(button.HSizePos(Zx(2), Zx(2)).VSizePos(1, 2)); }
	};

	FrameTop<Splitter>     head;
	StaticRect             typebox;
	DropList               typelist;
	WithDropChoice<Editor> typeedit;
	Editor                 name;
	Event<const String&>   typeset;
	Array<ItemProperty>    row;
	bool                   clearing = false;

	template <class T> T& Row(const char *label, const Value& defval);
	void ShowType(bool list);
};

// Image of an action as it is written in the .forms file
Image ActionImage(const String& id);

// The handlers of a form, one row each, with a button that goes to the code
class HandlerPanel : public PropertyPane {
public:
	HandlerPanel();

	// the name of a handler that is in the code shows bold
	void Set(const Vector<String>& action, const Vector<bool>& exists);

	Event<const String&> WhenGoto;

private:
	struct Line : ItemProperty {
		Button button;
		bool   exists = false;

		Value GetData() const override           { return (int)exists; } // bold if not defval
		Line();
	};

	Array<Line> line;
};
}

void RegisterFormsDesigner();
// Set by TheIDE: opens a .lay file in the layout designer
extern UPP::Event<const UPP::String&, const UPP::String&> FormsEditLayout;
// Set by TheIDE: opens the handler of (.forms file, form, action), adding it if missing
extern UPP::Event<const UPP::String&, const UPP::String&, const UPP::String&> FormsGotoHandler;
// Set by TheIDE: tells which handlers of (.forms file, form, actions) are in the sources
extern UPP::Event<const UPP::String&, const UPP::String&, const UPP::Vector<UPP::String>&,
                  UPP::Vector<bool>&> FormsCheckHandlers;
// Set by TheIDE: control classes described by the .usc files of the project
extern UPP::Event<UPP::Vector<UPP::String>&> FormsCustomCtrls;

#endif
