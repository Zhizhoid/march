#include <mrlogs.hpp>
#include <mrobj.hpp>
#include <mrsettings.hpp>
#include <mrundo.hpp>

namespace mr::undo {

UndoBuffer ub{};

UndoBuffer &get() {
    return ub;
}

void UndoBuffer::State::clear() {
    *this = State();
}

void UndoBuffer::clear() {
    *this = UndoBuffer();
}

void UndoBuffer::commit() {
    MR_LOG_DEBUG("UndoBuffer: COMMIT");

    while (!empty() && st_cur != last_idx()) {
        pop_back();
    }

    if (full()) {
        MR_LOG_TRACE("Undo buffer full, dropping oldest state");
        pop_front();
    }

    st_cur = st_end;
    st_end = next_idx(st_end);

    store_state(st[st_cur]);
}

Status UndoBuffer::undo() {
    if (empty())
        return Status::ERROR;

    if (st_cur == st_beg)
        return Status::ERROR;

    MR_LOG_DEBUG("UndoBuffer: UNDO");

    st_cur = prev_idx(st_cur);
    apply_state(st[st_cur]);

    return Status::OK;
}

Status UndoBuffer::redo() {
    if (empty())
        return Status::ERROR;

    if (st_cur == last_idx())
        return Status::ERROR;

    MR_LOG_DEBUG("UndoBuffer: REDO");

    st_cur = next_idx(st_cur);
    apply_state(st[st_cur]);

    return Status::OK;
}

void UndoBuffer::store_state(State &state) {
    state.nodes.clear(); /* JIC */
    obj::store_compact(state.nodes);

    state.project_settings = settings::project::get();
}

void UndoBuffer::apply_state(const State &state) {
    obj::apply_compact(state.nodes);

    settings::project::set(state.project_settings);
}

size_t UndoBuffer::count() {
    return (st_end + ST_SLOT_COUNT - st_beg) % ST_SLOT_COUNT;
}

bool UndoBuffer::empty() {
    return count() == 0;
}

bool UndoBuffer::full() {
    return count() == UNDO_BUFFER_CAPACITY;
}

/* front ... [back] */
void UndoBuffer::pop_back() {
    assert(!empty());
    assert(st_cur != last_idx());

    st[last_idx()].clear();
    st_end = last_idx();
}

/* [front] ... back */
void UndoBuffer::pop_front() {
    assert(!empty());
    assert(st_cur != st_beg);

    st[st_beg].clear();
    st_beg = next_idx(st_beg);
}

size_t UndoBuffer::next_idx(size_t idx) {
    return (idx + 1) % ST_SLOT_COUNT;
}

size_t UndoBuffer::prev_idx(size_t idx) {
    return (idx - 1) % ST_SLOT_COUNT;
}

size_t UndoBuffer::last_idx() {
    return prev_idx(st_end);
}

}; // namespace mr::undo
