#ifndef RING_BUFFER_H
#define RING_BUFFER_H
#include "core.h"

template<typename _T, uint32_t N>
class ring_buffer_t {
private:
    _T       m_buffer[N]   { };
    uint32_t m_head         { };
    uint32_t m_tail         { };
    uint32_t m_size         { };

public:
    /// ***************************************************************************
    /// @brief  Add one item to the buffer
    /// @param  item: item to add
    /// @return false if buffer is full
    /// ***************************************************************************
    bool push(const _T& item) {
        if (is_full()) {
            return false;
        }

        m_buffer[m_head] = item;
        m_head = (m_head + 1) % N;
        m_size++;
        return true;
    }

    /// ***************************************************************************
    /// @brief  Add several items to the buffer, all or nothing
    /// @param  items: pointer to items to add
    /// @param  count: number of items to add
    /// @return false if there is not enough free space (buffer is not changed)
    /// ***************************************************************************
    bool push(const _T* items, uint32_t count) {
        if (count > get_free()) {
            return false;
        }
        
        for (uint32_t i = 0; i < count; i++) {
            m_buffer[m_head] = items[i];
            m_head = (m_head + 1) % N;
        }
        m_size += count;
        return true;
    }

    /// ***************************************************************************
    /// @brief  Remove oldest item from the buffer
    /// @param  item: output pointer for removed item
    /// @return false if buffer is empty
    /// ***************************************************************************
    bool pop(_T* item) {
        if (is_empty()) {
            return false;
        }

        *item = m_buffer[m_tail];
        m_tail = (m_tail + 1) % N;
        m_size--;
        return true;
    }

    void clear() {
        m_size = 0;
        m_head = 0;
        m_tail = 0;
    }

    uint32_t get_size() const { return m_size;      }
    uint32_t get_free() const { return N - m_size;  }
    bool     is_empty() const { return m_size == 0; }
    bool     is_full()  const { return m_size == N; }
};

#endif // RING_BUFFER_H
