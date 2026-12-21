#include <catch2/catch_test_macros.hpp>
#include <memory>
#include <resdata/nnc_info.hpp>
#include <resdata/nnc_vector.hpp>

TEST_CASE("Test NNC info structure", "[unittest]") {
    using nnc_info_ptr =
        std::unique_ptr<nnc_info_type, decltype(&nnc_info_free)>;

    GIVEN("An nnc_info") {
        size_t lgr_nr = 0;
        auto nnc_info = nnc_info_ptr(nnc_info_alloc(lgr_nr), &nnc_info_free);
        REQUIRE(nnc_info != nullptr);

        THEN("Initially it should be empty") {
            REQUIRE(nnc_info->get_lgr_nr() == lgr_nr);
            REQUIRE(nnc_info->get_size() == 0);
            REQUIRE(nnc_info->get_vector(lgr_nr) == nullptr);
        }

        THEN("Adding NNC connections updates the NNC info") {
            nnc_info->add_nnc(lgr_nr, 10, 0);
            nnc_info->add_nnc(lgr_nr, 20, 1);
            nnc_info->add_nnc(lgr_nr, 30, 2);

            REQUIRE(nnc_info->get_size() == 1);

            auto nnc_vector = nnc_info->get_vector(lgr_nr);
            REQUIRE(nnc_vector != nullptr);
            REQUIRE(nnc_vector->get_size() == 3);

            const auto &grid_indices =
                nnc_info->get_vector(lgr_nr)->get_grid_index_list();
            REQUIRE(grid_indices.size() == 3);
            REQUIRE(grid_indices[0] == 10);
            REQUIRE(grid_indices[1] == 20);
            REQUIRE(grid_indices[2] == 30);
        }

        THEN("Self vector accessor works correctly") {
            nnc_info->add_nnc(lgr_nr, 5, 10);

            auto self_vector = nnc_info->get_self_vector();
            REQUIRE(self_vector != nullptr);
            REQUIRE(self_vector->get_size() == 1);

            const auto &self_grid_indices = self_vector->get_grid_index_list();
            REQUIRE(self_grid_indices.size() == 1);
            REQUIRE(self_grid_indices[0] == 5);
        }

        THEN("Multiple LGR support works") {
            size_t lgr_nr_1 = 1;
            size_t lgr_nr_2 = 2;

            nnc_info->add_nnc(lgr_nr, 10, 0);
            nnc_info->add_nnc(lgr_nr_1, 20, 1);
            nnc_info->add_nnc(lgr_nr_2, 30, 2);

            REQUIRE(nnc_info->get_size() == 3);

            auto vec0 = nnc_info->get_vector(lgr_nr);
            auto vec1 = nnc_info->get_vector(lgr_nr_1);
            auto vec2 = nnc_info->get_vector(lgr_nr_2);

            REQUIRE(vec0 != nullptr);
            REQUIRE(vec1 != nullptr);
            REQUIRE(vec2 != nullptr);

            REQUIRE(vec0->get_lgr_nr() == lgr_nr);
            REQUIRE(vec1->get_lgr_nr() == lgr_nr_1);
            REQUIRE(vec2->get_lgr_nr() == lgr_nr_2);

            auto vec_idx0 = nnc_info->iget_vector(0);
            auto vec_idx1 = nnc_info->iget_vector(1);
            auto vec_idx2 = nnc_info->iget_vector(2);

            REQUIRE(vec_idx0 != nullptr);
            REQUIRE(vec_idx1 != nullptr);
            REQUIRE(vec_idx2 != nullptr);
        }
    }
}

TEST_CASE("NNC Vector", "[unittest]") {
    auto nnc_vec = make_nnc_vector(0);
    REQUIRE(nnc_vec != nullptr);
    REQUIRE(nnc_vec->get_lgr_nr() == 0);
    REQUIRE(nnc_vec->get_size() == 0);

    nnc_vec->add_nnc(10, 100);
    nnc_vec->add_nnc(20, 200);
    nnc_vec->add_nnc(30, 300);

    REQUIRE(nnc_vec->get_size() == 3);
    REQUIRE(nnc_vec->iget_grid_index(0) == 10);
    REQUIRE(nnc_vec->iget_nnc_index(0) == 100);
    REQUIRE(nnc_vec->iget_grid_index(1) == 20);
    REQUIRE(nnc_vec->iget_nnc_index(1) == 200);
    REQUIRE(nnc_vec->iget_grid_index(2) == 30);
    REQUIRE(nnc_vec->iget_nnc_index(2) == 300);

    const auto &grid_indices = nnc_vec->get_grid_index_list();
    const auto &nnc_indices = nnc_vec->get_nnc_index_list();
    REQUIRE(grid_indices.size() == 3);
    REQUIRE(nnc_indices.size() == 3);
    REQUIRE(grid_indices[0] == 10);
    REQUIRE(grid_indices[1] == 20);
    REQUIRE(grid_indices[2] == 30);
    REQUIRE(nnc_indices[0] == 100);
    REQUIRE(nnc_indices[1] == 200);
    REQUIRE(nnc_indices[2] == 300);

    REQUIRE(rd::NNCVector::equal(nnc_vec.get(), nnc_vec.get()));
    REQUIRE(!rd::NNCVector::equal(nnc_vec.get(), nullptr));
    REQUIRE(!rd::NNCVector::equal(nullptr, nnc_vec.get()));

    auto nnc_vec_diff = nnc_vector_ptr(nnc_vector_alloc(1),
                                       &nnc_vector_free); // Different lgr_nr
    nnc_vec_diff->add_nnc(10, 100);
    REQUIRE(!rd::NNCVector::equal(nnc_vec.get(), nnc_vec_diff.get()));
}
