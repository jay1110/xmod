#pragma once

#include <memory>
#include <new>

// Only the owners live in the DLL image. Handed-out addresses stay valid
// until the entire map is released, including across a fast map_restart.
template<typename T, int Capacity>
class CGameMapPool {
	std::unique_ptr<T> items[Capacity];
	int count = 0;

public:
	int size() const { return count; }
	T &operator[](int i) { return *items[i]; }

	T *append() {
		if (count == Capacity)
			return nullptr;
		T *item = new (std::nothrow) T();
		if (item)
			items[count++].reset(item);
		return item;
	}

	void discardLast() {
		if (count)
			items[--count].reset();
	}

	void clear() {
		while (count)
			discardLast();
	}
};
