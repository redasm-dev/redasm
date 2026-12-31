#include "mainwindow.h"
#include "dialogs/analyzer.h"
#include "dialogs/candidates.h"
#include "dialogs/decoder.h"
#include "dialogs/devgraphs.h"
#include "dialogs/flc.h"
#include "dialogs/memorymap.h"
#include "dialogs/table.h"
#include "dialogs/typedefs.h"
#include "models/container.h"
#include "models/externals.h"
#include "models/mappings.h"
#include "models/problems.h"
#include "models/segments.h"
#include "models/strings.h"
#include "statusbar.h"
#include "support/actions.h"
#include "support/settings.h"
#include "support/surfacerenderer.h"
#include "support/utils.h"
#include "views/welcome.h"
#include <QDragMoveEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QMimeData>

#define MW_GET_ACTION(x) m_ui.mw_actions.action(ui::MWActionType::x)
#define MW_GET_MENU(x) m_ui.mw_actions.menu(ui::MWActionType::x)

namespace {

void on_log(RDLogLevel level, const char* tag, const char* msg,
            void* userdata) {
    auto* mw = reinterpret_cast<MainWindow*>(userdata);
    mw->log(level, QString::fromUtf8(tag), QString::fromUtf8(msg));
}

} // namespace

MainWindow::MainWindow(const RDInitParams& params, QWidget* parent)
    : QMainWindow{parent}, m_ui{this} {
    utils::mainwindow = this;

    rd_set_log_callback(on_log, this);
    surface::init();
    rd_init(&params);

    this->setWindowIcon(utils::get_logo());
    this->load_window_state();
    this->load_recents();

    m_ui.statusbar->addPermanentWidget(statusbar::create_status_label(this),
                                       60);

    m_ui.statusbar->addPermanentWidget(
        statusbar::create_problems_button(m_ui.statusbar->height(), this));

    m_ui.statusbar->addPermanentWidget(
        statusbar::create_status_button(m_ui.statusbar->height(), this));

    this->show_welcome_view();

    connect(MW_GET_ACTION(FILE_EXIT), &QAction::triggered, this,
            &MainWindow::close);
    connect(MW_GET_ACTION(FILE_OPEN), &QAction::triggered, this,
            &MainWindow::select_file);
    connect(MW_GET_ACTION(FILE_SAVE), &QAction::triggered, this,
            &MainWindow::save_project);
    connect(MW_GET_ACTION(FILE_SAVE_AS), &QAction::triggered, this,
            &MainWindow::save_project_as);
    connect(MW_GET_ACTION(FILE_CLOSE), &QAction::triggered, this,
            &MainWindow::show_welcome_view);
    connect(MW_GET_ACTION(FILE_EXPORT_DATABASE), &QAction::triggered, this,
            &MainWindow::export_db);
    connect(MW_GET_ACTION(FILE_EXPORT_PATCH_INPUT), &QAction::triggered, this,
            &MainWindow::export_patch_input);
    connect(MW_GET_ACTION(VIEW_SEGMENTS), &QAction::triggered, this,
            &MainWindow::show_segments);
    connect(MW_GET_ACTION(VIEW_MAPPINGS), &QAction::triggered, this,
            &MainWindow::show_mappings);
    connect(MW_GET_ACTION(VIEW_SEGMENT_REGS), &QAction::triggered, this,
            &MainWindow::show_segment_regs);
    connect(MW_GET_ACTION(VIEW_STRINGS), &QAction::triggered, this,
            &MainWindow::show_strings);
    connect(MW_GET_ACTION(VIEW_TYPEDEFS), &QAction::triggered, this,
            &MainWindow::show_typedefs);
    connect(MW_GET_ACTION(VIEW_EXPORTED), &QAction::triggered, this,
            &MainWindow::show_exported);
    connect(MW_GET_ACTION(VIEW_IMPORTED), &QAction::triggered, this,
            &MainWindow::show_imported);

    connect(MW_GET_ACTION(VIEW_MEMORY_MAP), &QAction::triggered, this, [&]() {
        ContextView* ctxview = this->context_view();
        if(!ctxview) return;

        auto* dlgmemorymap = new MemoryMapDialog(ctxview->context(), this);
        dlgmemorymap->show();
    });

    connect(MW_GET_ACTION(TOOLS_FLC), &QAction::triggered, this, [&]() {
        ContextView* ctxview = this->context_view();
        if(!ctxview) return;
        auto* dlgflc = new FLCDialog(ctxview->context(), this);
        dlgflc->show();
    });

    connect(MW_GET_ACTION(TOOLS_DEV_DECODER), &QAction::triggered, this, [&]() {
        auto* dlgdecoder = new DecoderDialog(this);
        dlgdecoder->show();
    });

    connect(MW_GET_ACTION(TOOLS_DEV_GRAPHS), &QAction::triggered, this, [&]() {
        ContextView* ctxview = this->context_view();
        if(!ctxview) return;
        auto* dlggraphdots = new DevGraphsDialog(ctxview->context(), this);
        dlggraphdots->show();
    });

    connect(MW_GET_ACTION(ANALYSIS_PROBLEMS), &QAction::triggered, this,
            &MainWindow::show_problems);

    connect(MW_GET_ACTION(WINDOW_RESTORE_DEFAULT), &QAction::triggered, this,
            [&]() { REDasmSettings{}.restore_state(this); });

    connect(statusbar::problems_button(), &QPushButton::clicked, this,
            &MainWindow::show_problems);

    connect(statusbar::status_button(), &QPushButton::clicked, this, [&]() {
        ContextView* ctxview = this->context_view();
        if(ctxview) ctxview->toggle_pause();
    });
}

MainWindow::~MainWindow() {
    delete this->context_view(); // delete immediately
    rd_deinit();
    rd_set_log_callback(nullptr, nullptr);
}

void MainWindow::dragEnterEvent(QDragEnterEvent* e) {
    if(!e->mimeData()->hasUrls()) return;
    e->acceptProposedAction();
}

void MainWindow::dragMoveEvent(QDragMoveEvent* e) {
    if(!e->mimeData()->hasUrls()) return;
    e->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent* e) {
    const QMimeData* mimedata = e->mimeData();
    if(!mimedata->hasUrls()) return;

    QList<QUrl> urllist = mimedata->urls();
    QString filepath = urllist.first().toLocalFile();

    QFileInfo fi(filepath);
    if(!fi.isFile()) return;

    this->open_file(filepath);
    e->acceptProposedAction();
}

void MainWindow::load_window_state() {
    if(REDasmSettings{}.restore_state(this)) return;

    QRect position = this->frameGeometry();
    position.moveCenter(qApp->primaryScreen()->availableGeometry().center());
    this->move(position.topLeft());
}

void MainWindow::load_recents() {
    QMenu* mnurecents = MW_GET_MENU(FILE_RECENTS);
    mnurecents->clear();

    REDasmSettings settings;
    QStringList recents = settings.recent_files();
    mnurecents->setEnabled(!recents.empty());

    for(int i = 0; i < REDasmSettings::MAX_RECENT_FILES; i++) {
        if(i >= recents.length()) {
            QAction* action = mnurecents->addAction(QString{});
            action->setVisible(false);
            continue;
        }

        if(!QFileInfo().exists(recents[i])) continue;

        QAction* action =
            mnurecents->addAction(QString("%1 - %2").arg(i).arg(recents[i]));
        action->setData(recents[i]);

        connect(action, &QAction::triggered, this,
                [=]() { this->open_file(action->data().toString()); });
    }

    if(recents.empty()) return;

    mnurecents->addSeparator();
    QAction* action = mnurecents->addAction(tr("Clear"));

    connect(action, &QAction::triggered, this,
            [=]() { this->clear_recents(); });
}

void MainWindow::replace_view(QWidget* w) { // NOLINT
    w->setParent(m_ui.stackwidget);
    QWidget* oldwidget = m_ui.stackwidget->currentWidget();
    m_ui.stackwidget->addWidget(w);

    if(oldwidget) {
        m_ui.stackwidget->removeWidget(oldwidget);
        oldwidget->deleteLater();
    }
}

void MainWindow::show_welcome_view() { // NOLINT
    m_filepath.clear();

    // an empty title leaves X11's WM_NAME empty (Qt only fills _NET_WM_NAME
    // with the display name), so tools that look windows up by WM_NAME can't
    // find it
    this->setWindowTitle(qApp->applicationDisplayName());

    auto* welcomeview = new WelcomeView(m_ui.stackwidget);

    connect(welcomeview, &WelcomeView::open_requested, this,
            &MainWindow::select_file);
    connect(welcomeview, &WelcomeView::file_selected, this,
            &MainWindow::open_file);

    // try to get the current loaded file
    ContextView* old_cv = this->context_view();

    this->replace_view(welcomeview);
    this->enable_context_actions(false);

    // clear logs only if a file was loaded
    if(old_cv) m_ui.logview->clear();
}

void MainWindow::show_problems() {
    ContextView* ctxview = this->context_view();
    if(!ctxview) return;

    auto* dlg = new TableDialog("Problems", this);

    QObject::connect(dlg, &TableDialog::double_clicked, this,
                     [&, dlg](const QModelIndex& index) {
                         if(ContextView* cv = this->context_view(); cv) {
                             auto* m = static_cast<ProblemsModel*>(
                                 dlg->source_model());
                             cv->surface()->jump_to(m->address(index));
                         }
                     });

    dlg->set_model(new ProblemsModel(ctxview->context(), dlg));
    dlg->set_stretch_last_column(false);
    dlg->resize_column(2, QHeaderView::Stretch);
    dlg->resize_column(3, QHeaderView::ResizeToContents);
    dlg->show();
}

void MainWindow::show_context_view(RDContext* ctx) {
    REDasmSettings settings;
    settings.update_recent_files(m_filepath);
    this->load_recents(); // reload

    QDir::setCurrent(QString::fromUtf8(rd_get_working_dir(ctx)));
    this->setWindowTitle(QString::fromUtf8(rd_get_input_name(ctx)));

    auto* cv = new ContextView(ctx);
    this->replace_view(cv);
    cv->schedule_step();

    this->enable_context_actions(true);
}

void MainWindow::clear_recents() {
    REDasmSettings settings;
    settings.clear_recent_files();
    this->load_recents();

    if(!this->context_view()) this->show_welcome_view(); // Recreate Welcome Tab
}

ContextView* MainWindow::context_view() const {
    return qobject_cast<ContextView*>(m_ui.stackwidget->currentWidget());
}

bool MainWindow::can_close() const {
    if(this->context_view()) {
        QMessageBox msgbox{const_cast<MainWindow*>(this)};
        msgbox.setWindowTitle(tr("Closing"));
        msgbox.setText(tr("Are you sure?"));
        msgbox.setStandardButtons(QMessageBox::Yes | QMessageBox::No |
                                  QMessageBox::Cancel);

        if(msgbox.exec() != QMessageBox::Yes) return false;
    }

    return true;
}

void MainWindow::enable_context_actions(bool e) { // NOLINT
    MW_GET_MENU(FILE_EXPORT)->menuAction()->setVisible(e);

    MW_GET_ACTION(FILE_SAVE)->setVisible(e);
    MW_GET_ACTION(FILE_SAVE_AS)->setVisible(e);
    MW_GET_ACTION(FILE_CLOSE)->setVisible(e);

    MW_GET_MENU(VIEW)->menuAction()->setVisible(e);
    MW_GET_ACTION(VIEW_SEGMENT_REGS)->setVisible(e);
    MW_GET_ACTION(VIEW_SEGMENTS)->setVisible(e);
    MW_GET_ACTION(VIEW_MAPPINGS)->setVisible(e);
    MW_GET_ACTION(VIEW_STRINGS)->setVisible(e);
    MW_GET_ACTION(VIEW_TYPEDEFS)->setVisible(e);
    MW_GET_ACTION(VIEW_IMPORTED)->setVisible(e);
    MW_GET_ACTION(VIEW_EXPORTED)->setVisible(e);

    MW_GET_MENU(ANALYSIS)->menuAction()->setVisible(e);
    MW_GET_ACTION(ANALYSIS_GOTO)->setVisible(e);
    MW_GET_ACTION(ANALYSIS_REANALYZE)->setVisible(e);
    MW_GET_ACTION(ANALYSIS_REBASE)->setVisible(e);
    MW_GET_ACTION(ANALYSIS_PROBLEMS)->setVisible(e);

    MW_GET_ACTION(TOOLS_FLC)->setVisible(e);
    MW_GET_ACTION(TOOLS_DEV_GRAPHS)->setVisible(e);

    m_ui.act_tbseparator1->setVisible(e);
    m_ui.act_tbseparator2->setVisible(e);
    m_ui.act_tbseparator3->setVisible(e);

    if(!e) {
        statusbar::set_status_text(QString{});
        statusbar::problems_button()->hide();
        statusbar::status_button()->hide();
    }
}

QByteArray MainWindow::ask_working_dir() {
    QString dir = QFileDialog::getExistingDirectory(
        this, tr("destination is not writable, select another directory…"),
        QString{},
        QFileDialog::ShowDirsOnly | QFileDialog::DontUseNativeDialog);

    return dir.toUtf8(); // empty: cancelled
}

void MainWindow::open_file(const QString& filepath) {
    if(filepath.isEmpty()) return;

    if(QFileInfo{filepath}.suffix() == "rdx") {
        this->open_project(filepath);
        return;
    }

    if(const char* rdx = rd_project_find(qUtf8Printable(filepath), nullptr)) {
        QString rdxpath = QString::fromUtf8(rdx);

        auto answer = QMessageBox::question(
            this, "Project", tr("A project for this file exists. Open it?"),
            QMessageBox::Yes | QMessageBox::No);

        if(answer == QMessageBox::Yes) {
            this->open_project(rdxpath);
            return;
        }
    }

    this->test_file(filepath);
}

void MainWindow::test_file(const QString& filepath) {
    RDCandidateResult* cr = rd_test(qUtf8Printable(filepath));

    if(!cr) {
        QMessageBox::warning(this, "Open",
                             tr("Cannot open '%1'").arg(filepath));
        return;
    }

    m_filepath = filepath;
    this->choose_candidate(cr);
}

void MainWindow::choose_candidate(RDCandidateResult* cr) {
    auto* dlg = new CandidatesDialog(cr, this);

    connect(dlg, &QDialog::accepted, this, [this, cr, dlg]() {
        RDCandidate* c = dlg->sel_candidate;

        if(!c) {
            rd_candidateresult_destroy(cr);
            return;
        }

        RDAcceptParams params = dlg->accept_params; // copied: dlg goes away

        switch(rd_candidate_get_kind(c)) {
            case RD_CANDIDATE_LOADER: {
                this->accept_candidate(cr, c, params);
                break;
            }

            case RD_CANDIDATE_CONTAINER: {
                this->show_container(cr, c);
                break;
            }

            default: {
                qFatal("unreachable candidate kind");
                break;
            }
        }
    });

    connect(dlg, &QDialog::rejected, this,
            [cr]() { rd_candidateresult_destroy(cr); });
    connect(dlg, &QDialog::finished, dlg, &QObject::deleteLater);

    dlg->open();
}

void MainWindow::open_project(const QString& filepath) {
    if(filepath.isEmpty()) return;

    QByteArray workingdir;

    while(true) {
        RDAcceptResult res =
            rd_project_load(qUtf8Printable(filepath), workingdir.constData());

        switch(res.status) {
            case RD_ACCEPT_OK: {
                m_filepath = filepath;
                this->show_context_view(res.context);
                return;
            }

            case RD_ACCEPT_FAIL_WRITE: {
                workingdir = this->ask_working_dir();
                if(workingdir.isEmpty()) return;
                break; // try again
            }

            case RD_ACCEPT_FAIL: {
                QMessageBox::warning(this, "Project",
                                     "Project loading aborted");
                return;
            }

            default: qFatal("unreachable case %d", res.status); return;
        }
    }
}

void MainWindow::accept_candidate(RDCandidateResult* cr, const RDCandidate* c,
                                  RDAcceptParams params) {
    QByteArray workingdir; // keeps params.working_dir alive across retries
    RDAcceptResult res;

    while(true) {
        res = rd_accept(cr, c, &params);
        if(res.status != RD_ACCEPT_FAIL_WRITE) break;

        workingdir = this->ask_working_dir();
        if(workingdir.isEmpty()) break; // cancelled

        params.working_dir = workingdir.constData();
    }

    rd_candidateresult_destroy(cr); // the context doesn't need it

    if(res.status == RD_ACCEPT_OK)
        this->select_analyzers(res.context);
    else if(res.status == RD_ACCEPT_FAIL)
        QMessageBox::warning(this, "Loader", "Loading aborted");
}

void MainWindow::select_file() {
    QString s = QFileDialog::getOpenFileName(this, "Disassemble file…");
    if(!s.isEmpty()) this->open_file(s);
}

void MainWindow::save_project() {
    ContextView* cv = this->context_view();
    if(rd_project_save(cv->context(), nullptr)) return;

    QMessageBox::warning(this, "Project ",
                         "Failed to save project\nSee log for details.");
}

void MainWindow::save_project_as() {
    QString s = QFileDialog::getSaveFileName(this, "REDasm Project…", {},
                                             "Database File (*.rdx)");
    if(s.isEmpty()) return;

    if(!s.endsWith(".rdx")) s.append(".rdx");

    ContextView* cv = this->context_view();
    if(rd_project_save(cv->context(), qUtf8Printable(s))) return;

    QMessageBox::warning(
        this, "Project ",
        QString{"Failed to save project to '%1'\nSee log for details."}.arg(s));
}

void MainWindow::export_db() {
    QString s = QFileDialog::getSaveFileName(this, "Export database…", {},
                                             "Database File (*.db)");
    if(s.isEmpty()) return;

    if(!s.endsWith(".db")) s.append(".db");

    ContextView* cv = this->context_view();
    if(rd_export(cv->context(), qUtf8Printable(s), RD_EXPORT_DB)) return;

    QMessageBox::warning(
        this, "DB export",
        QString{"Database export to '%1' failed\nSee log for details."}.arg(s));
}

void MainWindow::export_patch_input() {
    QString s = QFileDialog::getSaveFileName(this, "Export patched input…", {},
                                             "Any File (*.*)");
    if(s.isEmpty()) return;

    ContextView* cv = this->context_view();
    if(rd_export(cv->context(), qUtf8Printable(s), RD_EXPORT_APPLY_PATCH))
        return;

    QMessageBox::warning(
        this, "Patched input export",
        QString{"Patched input export to '%1' failed\nSee log for details."}
            .arg(s));
}

void MainWindow::log(RDLogLevel level, const QString& tag, // NOLINT
                     const QString& msg) {
    m_ui.logview->log(level, tag, msg);
}

void MainWindow::select_analyzers(RDContext* ctx) {
    if(!rd_slice_is_empty(rd_get_analyzer_plugins(ctx))) {
        auto* dlganalyzers = new AnalyzerDialog(ctx, this);
        connect(dlganalyzers, &AnalyzerDialog::accepted, this,
                [&, ctx]() { this->show_context_view(ctx); });
        connect(dlganalyzers, &AnalyzerDialog::rejected, this,
                [&, ctx]() { rd_destroy(ctx); });
        dlganalyzers->show();
    }
    else {
        this->show_context_view(ctx);
    }
}

void MainWindow::show_container(RDCandidateResult* cr, const RDCandidate* c) {
    const RDContainerModel* m = rd_candidate_get_model(c);
    QString name = QString::fromUtf8(rd_candidate_get_name(c));

    if(!m) {
        QMessageBox::warning(this, "Container",
                             QString{"Cannot list contents of '%1'"}.arg(name));
        rd_candidateresult_destroy(cr);
        return;
    }

    auto* dlg = new TableDialog(name, this);

    connect(dlg, &QDialog::accepted, this, [this, cr, c, dlg]() {
        QModelIndex index = dlg->current_index();
        RDCandidateResult* member =
            index.isValid() ? rd_test_member(cr, c, index.row()) : nullptr;

        rd_candidateresult_destroy(cr); // the member's result is independent

        if(member)
            this->choose_candidate(member);
        else
            QMessageBox::warning(this, "Container", "Cannot open this member");
    });

    connect(dlg, &QDialog::rejected, this,
            [cr]() { rd_candidateresult_destroy(cr); });

    dlg->set_model(new ContainerModel(rd_candidate_get_model(c), dlg));
    dlg->resize_column(0, QHeaderView::Stretch);
    dlg->set_accept_on_double_click(true);
    dlg->set_stretch_last_column(false);
    dlg->set_button_box_visible(true);
    dlg->open();
}

void MainWindow::show_segments() {
    ContextView* ctxview = this->context_view();
    if(!ctxview) return;

    auto* dlg = new TableDialog("Segments", this);

    connect(dlg, &TableDialog::double_clicked, this,
            [&, ctxview, dlg](const QModelIndex& index) {
                auto* m = static_cast<SegmentsModel*>(dlg->source_model());
                ctxview->surface()->jump_to(m->address(index));
            });

    dlg->set_model(new SegmentsModel(ctxview->context(), dlg));
    dlg->resize_column(0, QHeaderView::Stretch);
    dlg->set_stretch_last_column(false);
    dlg->show();
}

void MainWindow::show_mappings() {
    ContextView* ctxview = this->context_view();
    if(!ctxview) return;

    auto* dlg = new TableDialog("Mappings", this);

    connect(dlg, &TableDialog::double_clicked, this,
            [&, ctxview, dlg](const QModelIndex& index) {
                auto* m = static_cast<MappingsModel*>(dlg->source_model());
                ctxview->surface()->jump_to(m->address(index));
            });

    dlg->set_model(new MappingsModel(ctxview->context(), dlg));
    dlg->show();
}

void MainWindow::show_segment_regs() { // NOLINT
    ContextView* ctxview = this->context_view();
    if(ctxview) ctxview->show_segment_regs();
}

void MainWindow::show_strings() {
    ContextView* ctxview = this->context_view();
    if(!ctxview) return;

    auto* dlg = new TableDialog("Strings", this);

    connect(dlg, &TableDialog::double_clicked, this,
            [&, dlg](const QModelIndex& index) {
                ContextView* cv = this->context_view();
                if(!cv) return;

                auto* m = static_cast<StringsModel*>(dlg->model());
                cv->surface()->jump_to(m->address(index));
                dlg->accept();
            });

    auto* stringsmodel = new StringsModel(ctxview->context(), dlg);

    dlg->set_model(stringsmodel);
    dlg->set_stretch_last_column(false);
    dlg->resize_column(3, QHeaderView::Stretch);
    dlg->show();
}

void MainWindow::show_typedefs() {
    ContextView* ctxview = this->context_view();
    if(!ctxview) return;

    auto* dlg = new TypeDefsDialog(ctxview->context(), this);
    dlg->show();
}

void MainWindow::show_exported() {
    ContextView* ctxview = this->context_view();
    if(!ctxview) return;

    auto* dlg = new TableDialog("Exported", this);

    connect(dlg, &TableDialog::double_clicked, this,
            [&, dlg](const QModelIndex& index) {
                ContextView* cv = this->context_view();
                if(!cv) return;

                auto* m = static_cast<ExternalsModel*>(dlg->source_model());
                cv->surface()->jump_to(m->address(index));
                dlg->accept();
            });

    dlg->set_model(
        new ExternalsModel(ctxview->context(), RD_EXT_EXPORTED, dlg));
    dlg->set_stretch_last_column(false);
    dlg->resize_column(2, QHeaderView::Stretch);
    dlg->show();
}

void MainWindow::show_imported() {
    ContextView* ctxview = this->context_view();
    if(!ctxview) return;

    auto* dlg = new TableDialog("Imported", this);

    connect(dlg, &TableDialog::double_clicked, this,
            [&, dlg](const QModelIndex& index) {
                ContextView* cv = this->context_view();
                if(!cv) return;

                auto* m = static_cast<ExternalsModel*>(dlg->source_model());
                cv->surface()->jump_to(m->address(index));
                dlg->accept();
            });

    dlg->set_model(
        new ExternalsModel(ctxview->context(), RD_EXT_IMPORTED, dlg));
    dlg->set_stretch_last_column(false);
    dlg->resize_column(2, QHeaderView::Stretch);
    dlg->show();
}

void MainWindow::closeEvent(QCloseEvent* e) {
    if(this->can_close()) {
        REDasmSettings{}.save_state(this);
        QWidget::closeEvent(e);
        Q_EMIT closed();
    }
    else {
        e->ignore();
    }
}
