#include "FormDes.h"

namespace Upp {

static void SaveItems(String& r, const Array<FormItem>& items, int level)
{
	String tab('\t', level);
	r << "{\n";
	for(const FormItem& m : items) {
		r << tab << '\t';
		if(m.kind == FormItem::ITEM)
			r << "item " << m.action << ";\n";
		else
		if(m.kind == FormItem::SEPARATOR)
			r << "separator;\n";
		else {
			r << "sub " << AsCString(m.text) << ' ';
			SaveItems(r, m.sub, level + 1);
		}
	}
	r << tab << "}\n";
}

static void SaveNode(String& r, const FormNode& n, int level)
{
	String tab('\t', level);
	if(n.kind == FormNode::SPLITTER) {
		r << "splitter " << n.name << (n.vert ? " vert {\n" : " horz {\n");
		if(n.pos.GetCount()) {
			r << tab << "\tpos ";
			for(int i = 0; i < n.pos.GetCount(); i++)
				r << (i ? ", " : "") << n.pos[i];
			r << ";\n";
		}
		for(const FormNode& c : n.child) {
			r << tab << '\t';
			SaveNode(r, c, level + 1);
		}
		r << tab << "}\n";
	}
	else
	if(n.kind == FormNode::TABS) {
		r << "tabs " << n.name << " {\n";
		for(const FormNode& c : n.child) {
			r << tab << "\ttab " << AsCString(c.tab) << ' ';
			SaveNode(r, c, level + 1);
		}
		r << tab << "}\n";
	}
	else
		r << (n.kind == FormNode::LAYOUT ? "layout " : "ctrl ")
		  << n.name << " : " << n.type << ";\n";
}

// Writes the canonical form of the file. Comments are not preserved.
String SaveForms(const FormFile& f)
{
	static const char *decor[] = { "menubar", "toolbar", "statusbar", "frame", "splitframe", "popup" };
	String r = "forms 1;\n";
	for(const String& l : f.layouts)
		r << "layouts " << AsCString(l) << ";\n";
	for(const Form& q : f.form) {
		r << "\nform " << q.name << " : " << q.base << " {\n";
		if(!IsNull(q.title))
			r << "\ttitle " << AsCString(q.title) << ";\n";
		if(q.size.cx > 0)
			r << "\tsize " << q.size.cx << ", " << q.size.cy << ";\n";
		if(q.sizeable)
			r << "\tsizeable;\n";
		if(q.zoomable)
			r << "\tzoomable;\n";
		for(const FormAction& a : q.action) {
			r << "\taction " << a.name << " { text " << AsCString(a.text) << ';';
			if(!IsNull(a.image))
				r << " image " << a.image << ';';
			if(!IsNull(a.key))
				r << " key " << a.key << ';';
			if(!IsNull(a.help))
				r << " help " << AsCString(a.help) << ';';
			r << " }\n";
		}
		for(const FormDecor& d : q.decor) {
			r << '\t' << decor[d.kind] << ' ';
			if(!IsNull(d.side))
				r << d.side << ' ';
			r << d.name;
			if(d.kind == FormDecor::STATUSBAR)
				r << ";\n";
			else
			if(d.kind == FormDecor::FRAME || d.kind == FormDecor::SPLITFRAME)
				r << " : " << d.type << " { size " << d.size << "; }\n";
			else {
				r << ' ';
				SaveItems(r, d.item, 1);
			}
		}
		if(q.content) {
			r << "\tcontent ";
			SaveNode(r, *q.content, 1);
		}
		r << "}\n";
	}
	return r;
}

}
