#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>

#include <resdata/nnc_info.hpp>

void rd::NNCInfo::add_vector(std::unique_ptr<NNCVector> &&nnc_vector) {
    size_t lgr_index = nnc_vector->get_lgr_nr();
    this->lgr_list.push_back(std::move(nnc_vector));
    if (lgr_index >= this->lgr_index_map.size())
        this->lgr_index_map.resize(lgr_index + 1, std::nullopt);
    this->lgr_index_map.at(lgr_index) = this->lgr_list.size() - 1;
}

rd::NNCVector *rd::NNCInfo::get_vector(size_t lgr_nr) const {
    if (lgr_nr >= this->lgr_index_map.size())
        return nullptr;

    const auto &lgr_index = this->lgr_index_map[lgr_nr];
    if (!lgr_index)
        return nullptr;
    return this->lgr_list[lgr_index.value()].get();
}

void rd::NNCInfo::add_nnc(size_t lgr_nr, size_t global_cell_number,
                          size_t nnc_index) {
    if (!this->get_vector(lgr_nr))
        this->add_vector(std::make_unique<NNCVector>(lgr_nr));
    this->get_vector(lgr_nr)->add_nnc(global_cell_number, nnc_index);
}

bool rd::NNCInfo::equal(const NNCInfo *nnc_info1, const NNCInfo *nnc_info2) {
    if (nnc_info1 == nnc_info2)
        return true;

    if (nnc_info1 == nullptr || nnc_info2 == nullptr)
        return false;

    if (nnc_info1->lgr_nr != nnc_info2->lgr_nr)
        return false;

    if (nnc_info1->lgr_index_map.empty() || nnc_info2->lgr_index_map.empty())
        return nnc_info1->lgr_index_map.size() ==
               nnc_info2->lgr_index_map.size();

    size_t max_lgr_nr = std::max(nnc_info1->lgr_index_map.size(),
                                 nnc_info2->lgr_index_map.size());
    for (size_t lgr_nr = 0; lgr_nr < max_lgr_nr; lgr_nr++) {
        if (!NNCVector::equal(nnc_info1->get_vector(lgr_nr),
                              nnc_info2->get_vector(lgr_nr)))
            return false;
    }
    return true;
}
