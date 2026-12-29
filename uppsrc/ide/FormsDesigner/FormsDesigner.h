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
	VectorMap<String, Ctrl *>        named;
	VectorMap<String, String>        parent; // element -> containing splitter or tabs
	VectorMap<String, Tuple<TabCtrl *, int>> tabbed; // pages of the tabs

	template <class T> T& Make()                     { return static_cast<T&>(owned.Add(new T)); }

	Ctrl& MakeCtrl(const String& type, const String& name);
	Ctrl& MakeLayout(LayoutData& l, int depth);
	Ctrl& MakeNode(const FormNode& n);
	void  Items(Bar& bar, const Array<FormItem>& items);
};

void ShowFormPreview(const Form& form, FormLayouts& layouts);

}

void RegisterFormsDesigner();

#endif
