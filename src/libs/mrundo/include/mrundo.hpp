#pragma once

#include <mrcommon.hpp>
#include <mrobj.hpp>
#include <mrsettings.hpp>
#include <vector>

namespace mr::undo {

/* should be >1 */
inline constexpr size_t UNDO_BUFFER_CAPACITY = 63;

class UndoBuffer {
  public:
    void clear();

    void commit();
    Status undo();
    Status redo();

    size_t count();
    bool empty();
    bool full();

  private:
    /* +1 to distinguish full from empty */
    static constexpr size_t ST_SLOT_COUNT = UNDO_BUFFER_CAPACITY + 1;

    struct State {
        std::vector<obj::Node> nodes;
        settings::project::ProjectSettings project_settings;
        void clear();
    };

    std::array<State, ST_SLOT_COUNT> st{};
    size_t st_beg = 0;
    size_t st_cur = 0; /* only valid if not empty() */
    size_t st_end = 0;

    void pop_back();
    void pop_front();

    static size_t next_idx(size_t idx);
    static size_t prev_idx(size_t idx);
    size_t last_idx();

    void store_state(State &state);
    void apply_state(const State &state);
};

UndoBuffer &get();

} // namespace mr::undo
