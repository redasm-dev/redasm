#include "candidates.h"
#include "support/utils.h"
#include <QPushButton>

CandidatesDialog::CandidatesDialog(RDCandidateResult* cr, QWidget* parent)
    : QDialog{parent}, m_ui{this}, m_candidateresult{cr} {
    utils::configure_hex_input(m_ui.lebaseaddress);
    utils::configure_hex_input(m_ui.leentrypoint);
    utils::configure_hex_input(m_ui.leaddress);
    utils::configure_hex_input(m_ui.leoffset);

    m_candidates = rd_candidateresult_get_candidates(cr);

    m_ui.pbresetoptions->setVisible(false);

    m_loaderoptionsmodel = new CandidateOptionsModel(m_ui.tvoptions);
    m_ui.tvoptions->setModel(m_loaderoptionsmodel);
    m_ui.tvoptions->header()->setSectionResizeMode(
        0, QHeaderView::ResizeToContents);
    m_ui.tvoptions->header()->setSectionResizeMode(1, QHeaderView::Stretch);

    this->accept_params.min_string = RD_MIN_STRING_LENGTH;

    m_ui.gbaddressing->setEnabled(false);
    m_ui.lebaseaddress->setText(QString{"0"}.repeated(sizeof(u32) * 2));
    m_ui.leentrypoint->setText(QString{"0"}.repeated(sizeof(u32) * 2));
    m_ui.leaddress->setText(QString{"0"}.repeated(sizeof(u32) * 2));
    m_ui.leoffset->setText(QString{"0"}.repeated(sizeof(u32) * 2));

    this->populate_processors();

    m_ui.tbvcandidates->setColumnCount(2);
    m_ui.tbvcandidates->setHorizontalHeaderLabels({"Candidate", "Kind"});

    QHeaderView* header = m_ui.tbvcandidates->horizontalHeader();
    header->setStretchLastSection(false);
    header->setSectionResizeMode(0, QHeaderView::Stretch);
    header->setSectionResizeMode(1, QHeaderView::ResizeToContents);

    RDCandidate* const* it;
    rd_slice_each(it, m_candidates) {
        int row = m_ui.tbvcandidates->rowCount();
        m_ui.tbvcandidates->insertRow(row);

        const RDCandidate* c = *it;
        const char* name = rd_candidate_get_name(c);

        QString kind_str;

        switch(rd_candidate_get_kind(c)) {
            case RD_CANDIDATE_LOADER: kind_str = "Loader"; break;
            case RD_CANDIDATE_CONTAINER: kind_str = "Container"; break;
            default: break;
        }

        // clang-format off
        m_ui.tbvcandidates->setItem(row, 0, new QTableWidgetItem(QString::fromUtf8(name)));
        m_ui.tbvcandidates->setItem(row, 1, new QTableWidgetItem(kind_str));
        // clang-format on
    }

    m_ui.tbvcandidates->resizeRowsToContents();

    connect(m_ui.tbvcandidates, &QTableWidget::currentItemChanged, this,
            &CandidatesDialog::on_candidate_changed);

    connect(m_ui.cbprocessors, &QComboBox::currentIndexChanged, this,
            &CandidatesDialog::on_processor_changed);

    connect(m_ui.sbminstring, &QSpinBox::valueChanged, this,
            &CandidatesDialog::update_min_string);

    connect(m_ui.lebaseaddress, &QLineEdit::textChanged, this,
            &CandidatesDialog::update_base_address);

    connect(m_ui.leentrypoint, &QLineEdit::textChanged, this,
            &CandidatesDialog::update_entry_point);

    connect(m_ui.leaddress, &QLineEdit::textChanged, this,
            &CandidatesDialog::update_address);

    connect(m_ui.leoffset, &QLineEdit::textChanged, this,
            &CandidatesDialog::update_offset);

    connect(m_ui.pbresetoptions, &QPushButton::clicked, m_loaderoptionsmodel,
            &CandidateOptionsModel::reset_default);

    connect(m_ui.tabs, &QTabWidget::currentChanged, this,
            [&](int index) { m_ui.pbresetoptions->setVisible(index == 1); });

    // Trigger "on_candidate_changed"
    if(!rd_slice_is_empty(m_candidates)) m_ui.tbvcandidates->selectRow(0);

    this->validate_fields();
}

void CandidatesDialog::on_candidate_changed(QTableWidgetItem* current,
                                            QTableWidgetItem* previous) {
    Q_UNUSED(previous);

    int currentrow = current->row();

    auto disable_all = [&]() {
        m_ui.tabs->tabBar()->setTabEnabled(1, false);
        m_ui.tabs->setCurrentIndex(0);
        m_ui.gbaddressing->setEnabled(false);
        this->sel_candidate = nullptr;
    };

    if(currentrow == -1) {
        disable_all();
        return;
    }

    this->sel_candidate = rd_slice_at(m_candidates, currentrow);
    m_ui.sbminstring->setValue(RD_MIN_STRING_LENGTH);

    RDPluginOptionSlice opts = rd_candidate_get_options(this->sel_candidate);
    m_ui.tabs->tabBar()->setTabEnabled(1, !rd_slice_is_empty(opts));
    m_loaderoptionsmodel->set_candidate(this->sel_candidate);
    m_ui.tvoptions->expandAll();

    switch(rd_candidate_get_kind(this->sel_candidate)) {
        case RD_CANDIDATE_LOADER: {
            m_ui.tabs->widget(0)->setEnabled(true);

            const RDProcessorPlugin* p =
                rd_candidate_get_processor_plugin(this->sel_candidate);

            for(int i = 0; i < m_ui.cbprocessors->count(); i++) {
                if(m_ui.cbprocessors->itemData(i).toString() == p->id) {
                    m_ui.cbprocessors->setCurrentIndex(i);
                    return;
                }
            }

            m_ui.cbprocessors->setCurrentIndex(-1);
            break;
        }

        case RD_CANDIDATE_CONTAINER: {
            m_ui.tabs->widget(0)->setEnabled(false);
            break;
        }

        default: disable_all(); break;
    }

    this->validate_fields();
}

void CandidatesDialog::on_processor_changed(int currentrow) {
    int loaderidx = m_ui.tbvcandidates->currentRow();

    if(loaderidx != -1 && currentrow != -1) {
        QVariant d = m_ui.cbprocessors->itemData(currentrow);
        this->accept_params.processorplugin =
            rd_processor_find(qUtf8Printable(d.toString()));
    }
    else {
        this->accept_params.processorplugin = nullptr;
    }

    this->validate_fields();
}

void CandidatesDialog::populate_processors() const {
    RDPluginSlice plugins = rd_get_all_processor_plugins();

    const RDPlugin** it;
    rd_slice_each(it, plugins) {
        m_ui.cbprocessors->addItem((*it)->processor->name,
                                   (*it)->processor->id);
    }
}

void CandidatesDialog::update_min_string() {
    this->accept_params.min_string = m_ui.sbminstring->value();
}

void CandidatesDialog::update_base_address() {
    this->accept_params.addressing.baseaddress =
        m_ui.lebaseaddress->text().toULongLong(nullptr, 16);
    this->validate_fields();
}

void CandidatesDialog::update_entry_point() {
    this->accept_params.addressing.entrypoint =
        m_ui.leentrypoint->text().toULongLong(nullptr, 16);
    this->validate_fields();
}

void CandidatesDialog::update_address() {
    this->accept_params.addressing.address =
        m_ui.leentrypoint->text().toULongLong(nullptr, 16);
    this->validate_fields();
}

void CandidatesDialog::update_offset() {
    this->accept_params.addressing.offset =
        m_ui.leoffset->text().toULongLong(nullptr, 16);
    this->validate_fields();
}

void CandidatesDialog::validate_fields() { // NOLINT
    QPushButton* pb = m_ui.buttonbox->button(QDialogButtonBox::Ok);

    if(!this->sel_candidate || m_ui.cbprocessors->currentIndex() == -1) {
        pb->setEnabled(false);
        return;
    }

    RDCandidateKind kind = rd_candidate_get_kind(this->sel_candidate);

    if(kind == RD_CANDIDATE_LOADER) {
        const RDLoaderPlugin* l =
            rd_candidate_get_loader_plugin(this->sel_candidate);

        if(l->flags & RD_LF_MANUAL) {
            pb->setEnabled(!m_ui.lebaseaddress->text().isEmpty() &&
                           !m_ui.leentrypoint->text().isEmpty() &&
                           !m_ui.leaddress->text().isEmpty() &&
                           !m_ui.leoffset->text().isEmpty());
        }
        else {
            pb->setEnabled(true);
        }
    }
    else {
        pb->setEnabled(kind == RD_CANDIDATE_CONTAINER);
    }
}
