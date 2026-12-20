#include <cstdlib>
#include <ctime>

#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <map>
#include <iostream>
#include <fmt/format.h>

#include <resdata/rd_rsthead.hpp>
#include <resdata/rd_file.hpp>
#include <resdata/rd_kw.hpp>
#include <resdata/rd_kw_magic.hpp>
#include <resdata/rd_util.hpp>
#include <resdata/rd_grid.hpp>
#include <resdata/rd_file_view.hpp>

#include <resdata/well/well_const.hpp>
#include <resdata/well/well_conn.hpp>
#include <resdata/well/well_state.hpp>
#include <resdata/well/well_segment_collection.hpp>
#include <resdata/well/well_branch_collection.hpp>
#include <resdata/well/well_rseg_loader.hpp>

WellState::WellState(std::string well_name, size_t global_well_nr, bool open,
                     WellType type, int report_nr,
                     std::optional<time_t> valid_from)
    : name(well_name), valid_from_time(valid_from),
      valid_from_report(report_nr), global_well_nr(global_well_nr), open(open),
      type(type), is_MSW_well(false), oil_rate(0.0), gas_rate(0.0),
      water_rate(0.0), volume_rate(0.0), unit_system(UnitSystem::METRIC) {
    segments.reset(well_segment_collection_alloc());
    branches.reset(well_branch_collection_alloc());
    /* See documentation of the 'IWEL_UNDOCUMENTED_ZERO' in well_const.h */
    if ((type == WellType::ZERO) && open)
        throw std::invalid_argument("Invalid type value for open wells.");
}

void WellState::add_wellhead(const RSTHead &header, const rd::KW *iwel_kw,
                             size_t well_nr, const std::string &grid_name,
                             size_t grid_nr) {
    auto wellhead = WellConnection::read_wellhead(iwel_kw, header, well_nr);

    if (wellhead) {
        if (grid_nr >= this->index_wellhead.size())
            this->index_wellhead.resize(grid_nr + 1);
        this->name_wellhead[grid_name] = wellhead;
        this->index_wellhead[grid_nr] = std::move(wellhead);
    }
}

bool WellState::add_rates(rd::FileView *rst_view, size_t well_nr) {
    bool has_xwel_kw = rst_view->has_kw(XWEL_KW);
    if (has_xwel_kw) {
        const rd::KW *xwel_kw = rst_view->get_kw(XWEL_KW, 0);
        auto header = RSTHead::read(rst_view, -1);
        size_t offset = header.get_nxwelz() * well_nr;

        this->unit_system = header.unit_system;
        this->oil_rate = xwel_kw->at<double>(offset + XWEL_RES_ORAT_ITEM);
        this->gas_rate = xwel_kw->at<double>(offset + XWEL_RES_GRAT_ITEM);
        this->water_rate = xwel_kw->at<double>(offset + XWEL_RES_WRAT_ITEM);
        this->volume_rate = xwel_kw->at<double>(offset + XWEL_RESV_ITEM);
    }
    return has_xwel_kw;
}

/** This function assumes that the rd_file state has been restricted
  to one LGR block.

  Returns nullopt if the well is not found in this LGR at all. */
std::optional<size_t> WellState::get_lgr_well_nr(rd::FileView *file_view) {
    if (file_view->has_kw(ZWEL_KW)) {
        auto header = RSTHead::read(file_view, -1);
        const rd::KW *zwel_kw = file_view->get_kw(ZWEL_KW, 0);
        const size_t num_wells = header.get_nwells();
        const size_t nzwelz = header.get_nzwelz();
        if (num_wells == 0 || nzwelz == 0)
            return std::nullopt;

        for (size_t well_nr = 0; well_nr < num_wells; well_nr++) {
            if (this->name ==
                rd::strip_spaces(zwel_kw->at<std::string>(well_nr * nzwelz)))
                return well_nr;
        }
    }
    // The well is not in this LGR at all.
    return std::nullopt;
}

WellType well_state_translate_rd_type_int(int int_type) {
    auto type = WellType::ZERO;

    switch (int_type) {
        /* See documentation of the 'IWEL_UNDOCUMENTED_ZERO' in well_const.h */
    case (IWEL_UNDOCUMENTED_ZERO):
        type = WellType::ZERO;
        break;
    case (IWEL_PRODUCER):
        type = WellType::PRODUCER;
        break;
    case (IWEL_OIL_INJECTOR):
        type = WellType::OIL_INJECTOR;
        break;
    case (IWEL_GAS_INJECTOR):
        type = WellType::GAS_INJECTOR;
        break;
    case (IWEL_WATER_INJECTOR):
        type = WellType::WATER_INJECTOR;
        break;
    default:
        throw std::invalid_argument(
            fmt::format("Invalid type value {}", int_type));
    }
    return type;
}

/** This function assumes that the rd_file state has been restricted
    to one LGR block. */
void WellState::add_connections(rd::FileView *rst_view,
                                const std::string &grid_name, size_t grid_nr,
                                size_t well_nr) {

    auto header = RSTHead::read(rst_view, -1);
    const rd::KW *iwel_kw = rst_view->get_kw(IWEL_KW, 0);

    add_wellhead(header, iwel_kw, well_nr, grid_name, grid_nr);

    if (rst_view->has_kw(ICON_KW)) {
        const rd::KW *icon_kw = rst_view->get_kw(ICON_KW, 0);
        if (!has_grid_connections(grid_name))
            this->connections[grid_name];

        {
            rd::KW *scon_kw = nullptr;
            if (rst_view->has_kw(SCON_KW))
                scon_kw = rst_view->get_kw(SCON_KW, 0);

            rd::KW *xcon_kw = nullptr;
            if (rst_view->has_kw(XCON_KW)) {
                xcon_kw = rst_view->get_kw(XCON_KW, 0);
            }

            const size_t iwel_offset = header.get_niwelz() * well_nr;
            const int raw_num_connections =
                iwel_kw->at<int>(iwel_offset + IWEL_CONNECTIONS_INDEX);
            if (raw_num_connections < 0)
                throw std::invalid_argument(fmt::format(
                    "Invalid IWEL in restart file: number of connections for "
                    "well {} was negative: {}",
                    well_nr, raw_num_connections));
            const size_t num_connections =
                static_cast<size_t>(raw_num_connections);

            for (size_t iconn = 0; iconn < num_connections; iconn++) {
                try {
                    this->connections[grid_name].push_back(
                        WellConnection::from_keywords(icon_kw, scon_kw, xcon_kw,
                                                      header, well_nr, iconn));
                } catch (const InvalidDirection &e) {
                    std::cerr << e.what() << std::endl;
                } catch (const InvalidConnection &e) {
                    std::cerr << e.what() << std::endl;
                }
            }
        }
    }
}

void WellState::add_global_connections(rd::FileView *rst_view, size_t well_nr) {
    add_connections(rst_view, RD_GRID_GLOBAL_GRID, 0, well_nr);
}

void WellState::add_LGR_connections(const rd::Grid *grid,
                                    rd::FileView *file_view) {
    // Go through all the LGRs and add connections; both in the bulk
    // grid and as wellhead.

    size_t num_lgr = grid->get_num_lgr();
    for (size_t lgr_index = 0; lgr_index < num_lgr; lgr_index++) {
        auto lgr_view = file_view->blockview(LGR_KW, LGR_KW, lgr_index);
        /* Even though the grid has LGR information the restart file is not required
           to have corresponding LGR information. This has for a long time been
           unchecked, and there might be bugs lurking based on the incorrect
           assumption that if the grid has LGR information then the corresponding LGR
           information can also be found in the restart file. */
        if (lgr_view) {
            const char *grid_name = grid->iget_lgr_name(lgr_index);
            auto well_nr = get_lgr_well_nr(lgr_view.get());
            if (well_nr)
                add_connections(lgr_view.get(), grid_name, lgr_index + 1,
                                *well_nr);
        }
    }
}

void WellState::add_connections(const rd::Grid *grid, rd::FileView *rst_view,
                                size_t well_nr) {

    add_global_connections(rst_view, well_nr);
    add_LGR_connections(grid, rst_view);
}

bool WellState::add_MSW(rd::FileView *rst_view, size_t well_nr,
                        bool load_segment_information) {

    if (rst_view->has_kw(ISEG_KW)) {
        auto rst_head = RSTHead::read(rst_view, -1);
        const rd::KW *iwel_kw = rst_view->get_kw(IWEL_KW, 0);
        const rd::KW *iseg_kw = rst_view->get_kw(ISEG_KW, 0);
        std::unique_ptr<well_rseg_loader_type, decltype(&well_rseg_loader_free)>
            rseg_loader(nullptr, well_rseg_loader_free);

        if (rst_view->has_kw(RSEG_KW)) {
            if (load_segment_information)
                rseg_loader.reset(well_rseg_loader_alloc(rst_view));

            int segment_count = well_segment_collection_load_from_kw(
                this->segments.get(), well_nr, iwel_kw, iseg_kw,
                rseg_loader.get(), rst_head, load_segment_information,
                &this->is_MSW_well);

            if (segment_count > 0) {

                auto it = this->connections.begin();
                while (it != this->connections.end()) {
                    well_segment_collection_add_connections(
                        this->segments.get(), it->first.c_str(), it->second);
                    it++;
                }

                well_segment_collection_link(this->segments.get());
                well_segment_collection_add_branches(this->segments.get(),
                                                     this->branches.get());
            }
            return true;
        }
    }
    return false;
}

std::shared_ptr<WellState>
WellState::read_wells_in_restart(rd::FileView *file_view, const rd::Grid *grid,
                                 int report_nr, size_t global_well_nr,
                                 bool load_segment_information) {
    if (file_view->has_kw(IWEL_KW)) {
        auto global_header = RSTHead::read(file_view, -1);
        const rd::KW *global_iwel_kw = file_view->get_kw(IWEL_KW, 0);
        const rd::KW *global_zwel_kw = file_view->get_kw(ZWEL_KW, 0);

        const size_t iwel_offset = global_header.get_niwelz() * global_well_nr;

        bool open =
            global_iwel_kw->at<int>(iwel_offset + IWEL_STATUS_INDEX) > 0;

        auto type = WellType::ZERO;

        {
            int int_type =
                global_iwel_kw->at<int>(iwel_offset + IWEL_TYPE_INDEX);
            type = well_state_translate_rd_type_int(int_type);
        }

        const size_t zwel_offset = global_header.get_nzwelz() * global_well_nr;
        std::string name =
            rd::strip_spaces(global_zwel_kw->at<std::string>(zwel_offset));

        auto well_state =
            std::make_shared<WellState>(name, global_well_nr, open, type,
                                        report_nr, global_header.sim_time);

        well_state->add_connections(grid, file_view, global_well_nr);
        if (file_view->has_kw(ISEG_KW))
            well_state->add_MSW(file_view, global_well_nr,
                                load_segment_information);

        well_state->add_rates(file_view, global_well_nr);
        return well_state;
    } else
        /* This seems a bit weird - have come over E300 restart files without the IWEL keyword. */
        return nullptr;
}
