// GENERATED from all.forms - do not edit
#ifndef FORMS_all_forms_AllForm_PanelForm
#define FORMS_all_forms_AllForm_PanelForm

template <class T>
struct WithAllForm : public T {
	MenuBar menu;
	ToolBar tool;
	StatusBar status;
	FrameLeft<TreeCtrl> lf;
	FrameTop<EditString> tf;
	FrameRight<ArrayCtrl> rf;
	FrameBottom<WithDropChoice<EditString> > bf;
	LineEdit ls;
	SplitterFrame ls_split;
	LineEdit ts;
	SplitterFrame ts_split;
	Upp::LineEdit bs;
	SplitterFrame bs_split;
	TabCtrl main;
	WithPaneLayout<ParentCtrl> one;
	Splitter sp;
	LineEdit a;
	LineEdit b;
	LineEdit c;
	LineEdit d;

	virtual void DoIt() {}

	void Add_DoIt(Bar& bar) {
		bar.Add("Do é", CtrlImg::open(), [this] { DoIt(); }).Key(K_CTRL | K_F5).Help("Help \\ text");
	}
	void menu_Bar(Bar& bar) {
		bar.Sub("&A", [this](Bar& bar) {
			Add_DoIt(bar);
			bar.Separator();
			bar.Sub("B", [this](Bar& bar) {
				Add_DoIt(bar);
			});
		});
	}
	void tool_Bar(Bar& bar) {
		Add_DoIt(bar);
		bar.Separator();
	}
	void pop_Bar(Bar& bar) {
		Add_DoIt(bar);
	}
	void Show_pop() {
		MenuBar::Execute([this](Bar& bar) { pop_Bar(bar); });
	}

	WithAllForm() {
		this->AddFrame(menu);
		menu.Set([this](Bar& bar) { menu_Bar(bar); });
		this->AddFrame(tool);
		tool.Set([this](Bar& bar) { tool_Bar(bar); });
		this->AddFrame(status);
		this->AddFrame(lf.Width(Zx(100)));
		this->AddFrame(tf.Height(Zy(20)));
		this->AddFrame(rf.Width(Zx(80)));
		this->AddFrame(bf.Height(Zy(20)));
		this->AddFrame(ls_split.Left(ls, Zx(50)));
		this->AddFrame(ts_split.Top(ts, Zy(50)));
		this->AddFrame(bs_split.Bottom(bs, Zy(50)));
		CtrlLayout(one);
		sp.Vert();
		sp << a;
		sp << b;
		sp << c;
		sp << d;
		sp.SetPos(2000);
		sp.SetPos(5000, 1);
		sp.SetPos(8000, 2);
		sp.SetPos(2000);
		sp.SetPos(5000, 1);
		sp.SetPos(8000, 2);
		main.Add(one.SizePos(), "Eén");
		main.Add(sp.SizePos(), "Two");
		this->Add(main.SizePos());
		this->Title("Alles één venster \"test\"");
		this->SetRect(Size(Zx(640), Zy(480)));
	}
};

template <class T>
struct WithPanelForm : public T {
	Splitter inner;
	WithPaneLayout<ParentCtrl> l;
	LineEdit r;

	WithPanelForm() {
		CtrlLayout(l);
		inner.Horz();
		inner << l;
		inner << r;
		this->Add(inner.SizePos());
	}
};

#endif
