// GENERATED from app.forms - do not edit
#ifndef FORMS_app_forms_MainForm
#define FORMS_app_forms_MainForm

template <class T>
struct WithMainForm : public T {
	MenuBar menu;
	ToolBar tool;
	StatusBar status;
	LineEdit props;
	SplitterFrame props_split;
	Splitter mainsplit;
	WithTreePaneLayout<ParentCtrl> left;
	Splitter rightsplit;
	WithDetailLayout<ParentCtrl> detail;
	TabCtrl pages;
	LineEdit log;
	DocEdit notes;
	LineEdit output;

	virtual void OnFileOpen() {}
	virtual void OnFileSave() {}
	virtual void OnExit() {}
	virtual void OnClearLog() {}

	void Add_OnFileOpen(Bar& bar) {
		bar.Add("&Open...", CtrlImg::open(), [this] { OnFileOpen(); }).Key(K_CTRL_O).Help("Open a file");
	}
	void Add_OnFileSave(Bar& bar) {
		bar.Add("&Save", CtrlImg::save(), [this] { OnFileSave(); }).Key(K_CTRL_S);
	}
	void Add_OnExit(Bar& bar) {
		bar.Add("E&xit", [this] { OnExit(); });
	}
	void Add_OnClearLog(Bar& bar) {
		bar.Add("Clear log", [this] { OnClearLog(); });
	}
	void menu_Bar(Bar& bar) {
		bar.Sub("&File", [this](Bar& bar) {
			Add_OnFileOpen(bar);
			Add_OnFileSave(bar);
			bar.Separator();
			Add_OnExit(bar);
		});
		bar.Sub("&View", [this](Bar& bar) {
			bar.Sub("&Log", [this](Bar& bar) {
				Add_OnClearLog(bar);
			});
		});
	}
	void tool_Bar(Bar& bar) {
		Add_OnFileOpen(bar);
		Add_OnFileSave(bar);
	}
	void logpopup_Bar(Bar& bar) {
		Add_OnClearLog(bar);
	}
	void Show_logpopup() {
		MenuBar::Execute([this](Bar& bar) { logpopup_Bar(bar); });
	}

	WithMainForm() {
		this->AddFrame(menu);
		menu.Set([this](Bar& bar) { menu_Bar(bar); });
		this->AddFrame(tool);
		tool.Set([this](Bar& bar) { tool_Bar(bar); });
		this->AddFrame(status);
		this->AddFrame(props_split.Right(props, Zx(140)));
		CtrlLayout(left);
		CtrlLayout(detail);
		pages.Add(log.SizePos(), "Log");
		pages.Add(notes.SizePos(), "Notes");
		rightsplit.Vert();
		rightsplit << detail;
		rightsplit << pages;
		rightsplit << output;
		rightsplit.SetPos(4000);
		rightsplit.SetPos(7000, 1);
		rightsplit.SetPos(4000);
		rightsplit.SetPos(7000, 1);
		mainsplit.Horz();
		mainsplit << left;
		mainsplit << rightsplit;
		mainsplit.SetPos(2500);
		this->Add(mainsplit.SizePos());
		this->Title("Forms demo");
		this->Sizeable();
		this->Zoomable();
		this->SetRect(Size(Zx(800), Zy(500)));
	}
};

#endif
