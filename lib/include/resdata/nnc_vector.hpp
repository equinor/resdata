#pragma once

#include <cstddef>
#include <vector>
#include <memory>

namespace rd {

/** The non neighbour connections from one cell to the cells of one grid
    (identified by lgr_nr). */
class NNCVector {
    size_t lgr_nr;
    std::vector<size_t> grid_index_list;
    std::vector<size_t> nnc_index_list;

public:
    explicit NNCVector(size_t lgr_nr) : lgr_nr(lgr_nr) {}

    const std::vector<size_t> &get_grid_index_list() const {
        return this->grid_index_list;
    }

    const std::vector<size_t> &get_nnc_index_list() const {
        return this->nnc_index_list;
    }

    size_t iget_nnc_index(size_t index) const {
        return this->nnc_index_list.at(index);
    }

    size_t iget_grid_index(size_t index) const {
        return this->grid_index_list.at(index);
    }

    void add_nnc(size_t global_cell_number, size_t nnc_index) {
        this->grid_index_list.push_back(global_cell_number);
        this->nnc_index_list.push_back(nnc_index);
    }

    size_t get_lgr_nr() const { return this->lgr_nr; }

    size_t get_size() const { return this->grid_index_list.size(); }

    /** Compares two vectors; two null pointers are equal, and a null pointer
        is never equal to a vector. */
    static bool equal(const NNCVector *vector1, const NNCVector *vector2) {
        if (vector1 == vector2)
            return true;

        if (vector1 == nullptr || vector2 == nullptr)
            return false;

        return vector1->lgr_nr == vector2->lgr_nr &&
               vector1->grid_index_list == vector2->grid_index_list &&
               vector1->nnc_index_list == vector2->nnc_index_list;
    }
};

} // namespace rd
