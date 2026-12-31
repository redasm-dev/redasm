#pragma once

#include "ui/tabledialog.h"
#include <QDialog>
#include <QHeaderView>

class TableDialog: public QDialog {
    Q_OBJECT

public:
    explicit TableDialog(QWidget* parent = nullptr);
    explicit TableDialog(const QString& title, QWidget* parent = nullptr);
    [[nodiscard]] QAbstractItemModel* model() const;
    [[nodiscard]] QAbstractItemModel* source_model() const;
    [[nodiscard]] QModelIndex current_index() const;
    void move_column(int fromidx, int toidx) const;
    void hide_column(int idx) const;
    void resize_column(int idx, QHeaderView::ResizeMode r) const;
    void set_stretch_last_column(bool b);
    void set_description(const QString& descr);
    void set_model(QAbstractItemModel* m);
    void set_button_box_visible(bool b);
    void set_header_visible(bool b);
    void set_accept_on_double_click(bool b);

private Q_SLOTS:
    void on_table_double_clicked(const QModelIndex& index);
    void on_table_clicked(const QModelIndex& index);
    void on_copy_feedback();

protected:
    bool eventFilter(QObject* watched, QEvent* e) override;
    void closeEvent(QCloseEvent* e) override;

Q_SIGNALS:
    void double_clicked(const QModelIndex& index);
    void clicked(const QModelIndex& index);
    void closed();

private:
    ui::TableDialog m_ui;
    bool m_dblclick_accept{false};
};
