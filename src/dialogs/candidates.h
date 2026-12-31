#pragma once

#include "models/loaderoptions.h"
#include "ui/candidatesdialog.h"
#include <QDialog>
#include <redasm/redasm.h>

class CandidatesDialog: public QDialog {
    Q_OBJECT

public:
    explicit CandidatesDialog(RDCandidateResult* cr, QWidget* parent = nullptr);

private Q_SLOTS:
    void on_candidate_changed(QTableWidgetItem* current,
                              QTableWidgetItem* previous);
    void on_processor_changed(int currentrow);
    void update_min_string();
    void update_base_address();
    void update_entry_point();
    void update_address();
    void update_offset();
    void validate_fields();

private:
    void populate_processors() const;

public:
    RDCandidate* sel_candidate{nullptr};
    RDAcceptParams accept_params{};

private:
    ui::CandidatesDialog m_ui;
    CandidateOptionsModel* m_loaderoptionsmodel;
    RDCandidateResult* m_candidateresult{nullptr};
    RDCandidateSlice m_candidates{};
};
