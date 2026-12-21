#include <cstdlib>

#include <vector>

#include <ert/util/test_util.hpp>

#include <resdata/nnc_vector.hpp>

void test_basic() {
    size_t lgr_nr = 100;
    auto vector = std::make_unique<rd::NNCVector>(lgr_nr);

    test_assert_size_t_equal(lgr_nr, vector->get_lgr_nr());

    vector->add_nnc(100, 1);
    vector->add_nnc(200, 2);
    vector->add_nnc(300, 3);

    vector->add_nnc(100, 4);
    vector->add_nnc(200, 5);
    vector->add_nnc(300, 6);

    test_assert_size_t_equal(6, vector->get_size());

    {
        const std::vector<size_t> &grid_index_list =
            vector->get_grid_index_list();
        const std::vector<size_t> &nnc_index_list =
            vector->get_nnc_index_list();

        test_assert_size_t_equal(6, nnc_index_list.size());
        test_assert_size_t_equal(1, nnc_index_list[0]);
        test_assert_size_t_equal(6, nnc_index_list[5]);

        test_assert_size_t_equal(6, grid_index_list.size());
        test_assert_size_t_equal(100, grid_index_list[0]);
        test_assert_size_t_equal(200, grid_index_list[1]);
        test_assert_size_t_equal(300, grid_index_list[2]);
    }
}

void test_copy() {
    size_t lgr_nr = 100;
    auto vector1 = std::make_unique<rd::NNCVector>(lgr_nr);
    auto vector2 = std::make_unique<rd::NNCVector>(lgr_nr);
    rd::NNCVector *vector3 = nullptr;

    test_assert_true(rd::NNCVector::equal(vector1.get(), vector2.get()));
    test_assert_false(rd::NNCVector::equal(vector1.get(), vector3));
    test_assert_false(rd::NNCVector::equal(vector3, vector1.get()));
    test_assert_true(rd::NNCVector::equal(vector3, vector3));

    vector1->add_nnc(100, 1);
    vector1->add_nnc(200, 2);
    test_assert_false(rd::NNCVector::equal(vector1.get(), vector2.get()));

    vector2->add_nnc(100, 1);
    vector2->add_nnc(200, 2);
    test_assert_true(rd::NNCVector::equal(vector1.get(), vector2.get()));

    vector1->add_nnc(300, 3);
    vector2->add_nnc(300, 30);
    test_assert_false(rd::NNCVector::equal(vector1.get(), vector2.get()));
}

int main(int argc, char **argv) {
    test_basic();
    test_copy();
    exit(0);
}
