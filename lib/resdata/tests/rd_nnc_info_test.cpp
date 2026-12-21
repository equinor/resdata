#include <cstdlib>

#include <vector>

#include <ert/util/test_util.hpp>
#include <ert/util/util.hpp>

#include <resdata/rd_grid.hpp>
#include <resdata/nnc_info.hpp>
#include <resdata/nnc_vector.hpp>
#include <resdata/rd_kw_magic.hpp>

void test_equal() {

    size_t lgr_nr = 1;
    nnc_info_type *nnc_info1 = nnc_info_alloc(lgr_nr);
    nnc_info_type *nnc_info2 = nnc_info_alloc(lgr_nr);

    test_assert_false(rd::NNCInfo::equal(NULL, nnc_info1));
    test_assert_false(rd::NNCInfo::equal(nnc_info1, NULL));

    test_assert_true(rd::NNCInfo::equal(nnc_info1, nnc_info2));

    nnc_info1->add_nnc(lgr_nr, 3, 0);
    test_assert_false(rd::NNCInfo::equal(nnc_info1, nnc_info2));

    nnc_info2->add_nnc(lgr_nr, 3, 0);
    test_assert_true(rd::NNCInfo::equal(nnc_info1, nnc_info2));

    nnc_info1->add_nnc(lgr_nr + 1, 10, 10);
    nnc_info2->add_nnc(lgr_nr + 2, 11, 11);
    test_assert_false(rd::NNCInfo::equal(nnc_info1, nnc_info2));

    nnc_info1->add_nnc(lgr_nr + 2, 11, 11);
    nnc_info2->add_nnc(lgr_nr + 1, 10, 10);
    test_assert_true(rd::NNCInfo::equal(nnc_info1, nnc_info2));
    nnc_info_free(nnc_info1);
    nnc_info_free(nnc_info2);
}

void basic_test() {
    size_t lgr_nr = 77;
    nnc_info_type *nnc_info = nnc_info_alloc(lgr_nr);

    test_assert_size_t_equal(lgr_nr, nnc_info->get_lgr_nr());
    test_assert_not_NULL(nnc_info);

    nnc_info->add_nnc(lgr_nr, 110, 0);

    nnc_info->add_nnc(1, 110, 1);
    nnc_info->add_nnc(1, 111, 2);

    nnc_vector_type *nnc_vector = nnc_info->get_vector(1);
    const std::vector<size_t> &nnc_cells =
        nnc_info->get_vector(1)->get_grid_index_list();
    test_assert_size_t_equal(nnc_cells.size(), 2);
    test_assert_ptr_equal(nnc_cells.data(),
                          nnc_vector->get_grid_index_list().data());

    nnc_vector_type *nnc_vector_null = nnc_info->get_vector(2);
    test_assert_NULL(nnc_vector_null);

    nnc_vector_type *nnc_vector_self = nnc_info->get_self_vector();
    const nnc_vector_type *nnc_vector_77 = nnc_info->get_vector(lgr_nr);
    test_assert_ptr_equal(nnc_vector_77, nnc_vector_self);

    const std::vector<size_t> &nnc_cells_77 =
        nnc_info->get_vector(lgr_nr)->get_grid_index_list();
    test_assert_ptr_equal(nnc_cells_77.data(),
                          nnc_vector_self->get_grid_index_list().data());

    test_assert_size_t_equal(2, nnc_info->get_size());
    test_assert_ptr_equal(nnc_info->get_vector(1), nnc_info->iget_vector(1));
    nnc_info_free(nnc_info);
}

int main(int argc, char **argv) {
    basic_test();
    test_equal();
    exit(0);
}
