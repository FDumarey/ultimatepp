#include "FormDes.h"

namespace Upp {

namespace {

struct Generator {
	const Form& f;
	String members, handlers, methods, ctor;

	Generator(const Form& f) : f(f) {}

	void Items(String& r, const Array<FormItem>& items, int level)
	{
		String tab('\t', level);
		for(const FormItem& m : items)
			if(m.kind == FormItem::ITEM)
				r << tab << "Add_" << m.action << "(bar);\n";
			else
			if(m.kind == FormItem::SEPARATOR)
				r << tab << "bar.Separator();\n";
			else {
				r << tab << "bar.Sub(" << AsCString(m.text) << ", [this](Bar& bar) {\n";
				Items(r, m.sub, level + 1);
				r << tab << "});\n";
			}
	}

	void Actions()
	{
		for(const FormAction& a : f.action) {
			handlers << "\tvirtual void " << a.name << "() {}\n";
			methods << "\tvoid Add_" << a.name << "(Bar& bar) {\n"
			        << "\t\tbar.Add(" << AsCString(a.text) << ", ";
			if(!IsNull(a.image))
				methods << a.image << "(), ";
			methods << "[this] { " << a.name << "(); })";
			if(!IsNull(a.key))
				methods << ".Key(" << a.key << ")";
			if(!IsNull(a.help))
				methods << ".Help(" << AsCString(a.help) << ")";
			methods << ";\n\t}\n";
		}
	}

	void Bar_(const FormDecor& d)
	{
		methods << "\tvoid " << d.name << "_Bar(Bar& bar) {\n";
		Items(methods, d.item, 2);
		methods << "\t}\n";
	}

	void Decor(const FormDecor& d)
	{
		switch(d.kind) {
		case FormDecor::MENUBAR:
		case FormDecor::TOOLBAR:
			members << '\t' << (d.kind == FormDecor::MENUBAR ? "MenuBar " : "ToolBar ") << d.name << ";\n";
			Bar_(d);
			ctor << "\t\tthis->AddFrame(" << d.name << ");\n"
			     << "\t\t" << d.name << ".Set([this](Bar& bar) { " << d.name << "_Bar(bar); });\n";
			break;
		case FormDecor::STATUSBAR:
			members << "\tStatusBar " << d.name << ";\n";
			ctor << "\t\tthis->AddFrame(" << d.name << ");\n";
			break;
		case FormDecor::FRAME: {
			bool lr = d.side == "left" || d.side == "right";
			String wrapper = "Frame" + InitCaps(d.side);
			members << '\t' << wrapper << '<' << d.type << (d.type.EndsWith(">") ? " " : "") << "> "
			        << d.name << ";\n";
			ctor << "\t\tthis->AddFrame(" << d.name << (lr ? ".Width(Zx(" : ".Height(Zy(")
			     << d.size << ")));\n";
			break;
		}
		case FormDecor::SPLITFRAME: {
			bool lr = d.side == "left" || d.side == "right";
			members << '\t' << d.type << ' ' << d.name << ";\n"
			        << "\tSplitterFrame " << d.name << "_split;\n";
			ctor << "\t\tthis->AddFrame(" << d.name << "_split." << InitCaps(d.side) << '(' << d.name
			     << ", " << (lr ? "Zx(" : "Zy(") << d.size << ")));\n";
			break;
		}
		case FormDecor::POPUP:
			Bar_(d);
			methods << "\tvoid Show_" << d.name << "() {\n"
			        << "\t\tMenuBar::Execute([this](Bar& bar) { " << d.name << "_Bar(bar); });\n"
			        << "\t}\n";
			break;
		}
	}

	void Node(const FormNode& n)
	{
		if(n.kind == FormNode::LAYOUT) {
			members << "\tWith" << n.type << "<ParentCtrl> " << n.name << ";\n";
			ctor << "\t\tCtrlLayout(" << n.name << ");\n";
			return;
		}
		if(n.kind == FormNode::CTRL) {
			members << '\t' << n.type << ' ' << n.name << ";\n";
			return;
		}
		members << '\t' << (n.kind == FormNode::TABS ? "TabCtrl " : "Splitter ") << n.name << ";\n";
		for(const FormNode& c : n.child)
			Node(c);
		if(n.kind == FormNode::TABS) {
			for(const FormNode& c : n.child)
				ctor << "\t\t" << n.name << ".Add(" << c.name << ".SizePos(), " << AsCString(c.tab) << ");\n";
			return;
		}
		ctor << "\t\t" << n.name << (n.vert ? ".Vert();\n" : ".Horz();\n");
		for(const FormNode& c : n.child)
			ctor << "\t\t" << n.name << " << " << c.name << ";\n";
		// SetPos clamps against the neighbouring positions, which still have their
		// defaults on the first pass, so more than one position needs a second pass
		for(int pass = 0; pass < (n.pos.GetCount() > 1 ? 2 : 1); pass++)
			for(int i = 0; i < n.pos.GetCount(); i++) {
				ctor << "\t\t" << n.name << ".SetPos(" << n.pos[i];
				if(i)
					ctor << ", " << i;
				ctor << ");\n";
			}
	}

	String Run()
	{
		Actions();
		for(const FormDecor& d : f.decor)
			Decor(d);
		if(f.content) {
			Node(*f.content);
			ctor << "\t\tthis->Add(" << f.content->name << ".SizePos());\n";
		}
		if(f.base == "TopWindow") {
			if(!IsNull(f.title))
				ctor << "\t\tthis->Title(" << AsCString(f.title) << ");\n";
			if(f.sizeable)
				ctor << "\t\tthis->Sizeable();\n";
			if(f.zoomable)
				ctor << "\t\tthis->Zoomable();\n";
			if(f.size.cx > 0)
				ctor << "\t\tthis->SetRect(Size(Zx(" << f.size.cx << "), Zy(" << f.size.cy << ")));\n";
		}
		String r;
		r << "template <class T>\n"
		  << "struct With" << f.name << " : public T {\n"
		  << members;
		if(handlers.GetCount())
			r << '\n' << handlers;
		if(methods.GetCount())
			r << '\n' << methods;
		r << "\n\tWith" << f.name << "() {\n" << ctor << "\t}\n};\n";
		return r;
	}
};

}

String GenerateFormsHeader(const FormFile& f, const String& source_name)
{
	// an include guard: TheIDE warns about #pragma once when it shows the header itself
	String guard = "FORMS_" + source_name;
	for(const Form& q : f.form)
		guard << '_' << q.name;
	for(int i = 0; i < guard.GetCount(); i++)
		if(!IsAlNum((byte)guard[i]))
			guard.Set(i, '_');
	String r;
	r << "// GENERATED from " << source_name << " - do not edit\n"
	  << "#ifndef " << guard << "\n"
	  << "#define " << guard << "\n";
	for(const Form& q : f.form)
		r << '\n' << Generator(q).Run();
	r << "\n#endif\n";
	return r;
}

}
