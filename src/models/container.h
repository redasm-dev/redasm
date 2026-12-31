#pragma once

#include <QAbstractListModel>
#include <redasm/redasm.h>

class ContainerModel: public QAbstractListModel {
    Q_OBJECT

public:
    explicit ContainerModel(const RDContainerModel* model,
                            QObject* parent = nullptr);

public:
    [[nodiscard]] QVariant data(const QModelIndex& index,
                                int role) const override;
    [[nodiscard]] QVariant headerData(int section, Qt::Orientation orientation,
                                      int role) const override;
    [[nodiscard]] int rowCount(const QModelIndex&) const override;

private:
    [[nodiscard]] int columnCount(const QModelIndex&) const override;

private:
    const RDContainerModel* m_model;
};
