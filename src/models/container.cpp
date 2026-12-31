#include "container.h"

ContainerModel::ContainerModel(const RDContainerModel* model, QObject* parent)
    : QAbstractListModel{parent}, m_model{model} {}

QVariant ContainerModel::data(const QModelIndex& index, int role) const {
    if(role == Qt::DisplayRole) {
        const char* cell =
            rd_container_model_get_cell(m_model, index.row(), index.column());
        return cell ? QString::fromUtf8(cell) : QVariant{}; // NULL = empty cell
    }

    return {};
}

QVariant ContainerModel::headerData(int section, Qt::Orientation orientation,
                                    int role) const {
    if(!m_model || orientation == Qt::Vertical || role != Qt::DisplayRole)
        return {};

    RDStringSlice columns = rd_container_model_get_columns(m_model);

    if(section < static_cast<int>(rd_slice_length(columns))) {
        const char* s = rd_slice_at(columns, section);
        return s ? QString::fromUtf8(s) : "";
    }

    return {};
}

int ContainerModel::rowCount(const QModelIndex&) const {
    return m_model ? rd_container_model_get_count(m_model) : 0;
}

int ContainerModel::columnCount(const QModelIndex&) const {
    return m_model ? static_cast<int>(
                         rd_container_model_get_columns(m_model).length)
                   : 0;
}
