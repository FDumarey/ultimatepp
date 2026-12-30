#include "FormDes.h"

namespace Upp {

// Editing operations on a form. A node is owned either by Form::content or by
// the child array of its parent.

namespace {

struct Place {
	FormNode *node = NULL;
	FormNode *parent = NULL;
	int       index = -1;
};

bool Locate(FormNode& n, FormNode *parent, int index, const String& name, Place& r)
{
	if(n.name == name) {
		r.node = &n;
		r.parent = parent;
		r.index = index;
		return true;
	}
	for(int i = 0; i < n.child.GetCount(); i++)
		if(Locate(n.child[i], &n, i, name, r))
			return true;
	return false;
}

Place Locate(Form& f, const String& name)
{
	Place r;
	if(f.content)
		Locate(*f.content, NULL, -1, name, r);
	return r;
}

void Spread(FormNode& n)
{
	n.pos.Clear();
	if(n.kind == FormNode::SPLITTER)
		for(int i = 1; i < n.child.GetCount(); i++)
			n.pos.Add(10000 * i / n.child.GetCount());
}

// Puts "wrapper" where p.node is now and returns the detached p.node
FormNode *Replace(Form& f, const Place& p, FormNode *wrapper)
{
	wrapper->tab = p.node->tab;
	FormNode *old;
	if(p.parent) {
		old = p.parent->child.Detach(p.index);
		p.parent->child.Insert(p.index, wrapper);
	}
	else {
		old = f.content.Detach();
		f.content.Attach(wrapper);
	}
	return old;
}

// Takes "name" out of the tree; a splitter left with one pane and tabs left
// with none disappear
FormNode *Take(Form& f, const String& name)
{
	Place p = Locate(f, name);
	if(!p.node)
		return NULL;
	if(!p.parent)
		return f.content.Detach();
	FormNode *r = p.parent->child.Detach(p.index);
	FormNode& up = *p.parent;
	if(up.kind == FormNode::SPLITTER && up.child.GetCount() == 1) {
		Place q = Locate(f, up.name);
		FormNode *last = up.child.Detach(0);
		last->tab = up.tab;
		delete Replace(f, q, last);
		last->tab = q.parent && q.parent->kind == FormNode::TABS ? last->tab : String();
	}
	else
	if(up.kind == FormNode::TABS && up.child.IsEmpty())
		delete Take(f, up.name);
	else
		Spread(up);
	return r;
}

}

FormNode *FindNode(Form& f, const String& name)
{
	return Locate(f, name).node;
}

FormNode *FindParent(Form& f, const String& name)
{
	return Locate(f, name).parent;
}

FormDecor *FindDecor(Form& f, const String& name)
{
	for(FormDecor& d : f.decor)
		if(d.name == name)
			return &d;
	return NULL;
}

String UniqueName(const Form& f, const String& prefix, const FormNode *also)
{
	Index<String> used;
	for(const FormAction& a : f.action)
		used.FindAdd(a.name);
	for(const FormDecor& d : f.decor)
		used.FindAdd(d.name);
	Vector<const FormNode *> todo;
	if(f.content)
		todo.Add(~f.content);
	if(also) // a node that is about to be inserted
		todo.Add(also);
	while(todo.GetCount()) {
		const FormNode *n = todo.Pop();
		used.FindAdd(n->name);
		for(const FormNode& c : n->child)
			todo.Add(&c);
	}
	for(int i = 1;; i++) {
		String s = prefix + AsString(i);
		if(used.Find(s) < 0)
			return s;
	}
}

// Takes ownership of "n". An empty or unknown target means the whole content.
void InsertNode(Form& f, const String& target, int where, FormNode *n)
{
	if(!f.content) {
		n->tab.Clear();
		f.content.Attach(n);
		return;
	}
	Place p = Locate(f, target);
	if(!p.node)
		p = Locate(f, f.content->name);
	FormNode& t = *p.node;

	if(where == AT_CENTER) {
		FormNode *tabs = t.kind == FormNode::TABS ? &t
		               : p.parent && p.parent->kind == FormNode::TABS ? p.parent : NULL;
		n->tab = n->name;
		if(tabs) {
			tabs->child.Add(n);
			return;
		}
		FormNode *w = new FormNode;
		w->kind = FormNode::TABS;
		w->name = UniqueName(f, "tabs", n);
		FormNode *old = Replace(f, p, w);
		old->tab = old->name;
		w->child.Add(old);
		w->child.Add(n);
		return;
	}

	bool vert = where == AT_TOP || where == AT_BOTTOM;
	bool before = where == AT_TOP || where == AT_LEFT;
	n->tab.Clear();
	if(t.kind == FormNode::SPLITTER && t.vert == vert) {
		t.child.Insert(before ? 0 : t.child.GetCount(), n);
		Spread(t);
		return;
	}
	if(p.parent && p.parent->kind == FormNode::SPLITTER && p.parent->vert == vert) {
		p.parent->child.Insert(before ? p.index : p.index + 1, n);
		Spread(*p.parent);
		return;
	}
	FormNode *w = new FormNode;
	w->kind = FormNode::SPLITTER;
	w->vert = vert;
	w->name = UniqueName(f, "split", n);
	FormNode *old = Replace(f, p, w);
	old->tab.Clear();
	w->child.Add(before ? n : old);
	w->child.Add(before ? old : n);
	Spread(*w);
}

bool MoveNode(Form& f, const String& name, const String& target, int where)
{
	Place p = Locate(f, name);
	if(!p.node || name == target || !p.parent)
		return false;
	Place inside;
	if(Locate(*p.node, NULL, -1, target, inside)) // cannot move into itself
		return false;
	// the target may be the container that disappears when "name" leaves it
	String to = target;
	String sibling;
	if(p.parent->child.GetCount() == 2)
		sibling = p.parent->child[1 - p.index].name;
	FormNode *n = Take(f, name);
	if(!FindNode(f, to))
		to = sibling;
	InsertNode(f, to, where, n);
	return true;
}

bool MovePage(Form& f, const String& name, int delta)
{
	Place p = Locate(f, name);
	if(!p.parent || p.parent->kind != FormNode::TABS)
		return false;
	int to = p.index + delta;
	if(to < 0 || to >= p.parent->child.GetCount())
		return false;
	p.parent->child.Swap(p.index, to);
	return true;
}

bool MoveDecor(Form& f, const String& name, int delta)
{
	for(int i = 0; i < f.decor.GetCount(); i++)
		if(f.decor[i].name == name) {
			int to = i + delta;
			if(to < 0 || to >= f.decor.GetCount())
				return false;
			f.decor.Swap(i, to);
			return true;
		}
	return false;
}

bool RemoveElement(Form& f, const String& name)
{
	for(int i = 0; i < f.decor.GetCount(); i++)
		if(f.decor[i].name == name) {
			f.decor.Remove(i);
			return true;
		}
	FormNode *n = Take(f, name);
	delete n;
	return n;
}

// Renames an element or an action; menu items follow the action
void Rename(Form& f, const String& from, const String& to)
{
	for(FormAction& a : f.action)
		if(a.name == from)
			a.name = to;
	Vector<Array<FormItem> *> todo;
	for(FormDecor& d : f.decor) {
		if(d.name == from)
			d.name = to;
		todo.Add(&d.item);
	}
	while(todo.GetCount())
		for(FormItem& m : *todo.Pop()) {
			if(m.kind == FormItem::ITEM && m.action == from)
				m.action = to;
			todo.Add(&m.sub);
		}
	if(FormNode *n = FindNode(f, from))
		n->name = to;
}

}
