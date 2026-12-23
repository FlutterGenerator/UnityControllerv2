#pragma once

//
// Created by GHr_Ryuuka on 05/12/2021.
//

#include "Includes.h"

namespace IL2Cpp {
	void Il2CppAttach();
	
	void *Il2CppGetImageByName(const char *image);
	void *Il2CppGetClassType(const char *image, const char *namespaze, const char *clazz);
	
	void Il2CppGetStaticFieldValue(const char *image, const char *namespaze, const char *clazz, const char *name, void *output);
	void Il2CppSetStaticFieldValue(const char *image, const char *namespaze, const char *clazz, const char *name, void* value);
	
	void *Il2CppGetMethodOffset(const char *image, const char *namespaze, const char *clazz, const char *name, int argsCount);
    void *Il2CppGetMethodOffset(const char *image, const char *namespaze, const char *clazz, const char *name, char **args,int argsCount);
    
	bool IsStub(const void *p); // true, если метод не найден
	size_t Il2CppGetFieldOffset(const char *image, const char *namespaze, const char *clazz, const char *name);

}
template<typename T> struct Il2CppArrayT {
    void *klass;
    void *monitor;
    void *bounds;
    int max_length;
    T m_Items[65535];

    int getLength() {
        return max_length;
    }

    T *getPointer() {
        return (T *)m_Items;
    }

    T &operator[](int i) {
        return m_Items[i];
    }

    T &operator[](int i) const {
        return m_Items[i];
    }
};

template<typename T>
using Array = Il2CppArrayT<T>;

struct Il2CppString {
    void *klass;
    void *monitor;
    int32_t length;
    uint16_t start_char;

    const char *CString();

    const wchar_t *WCString();

    static Il2CppString *Create(const char *s);
    static Il2CppString *Create(const wchar_t *s, int len);

    int getLength() {
        return length;
    }
};

typedef Il2CppString String;

template<typename T> struct Il2CppList {
    void *klass;
    void *unk1;
    Il2CppArrayT<T> *items;
    int size;
    int version;

    T *getItems() {
        return items->getPointer();
    }

    int getSize() {
        return size;
    }

    int getVersion() {
        return version;
    }

    T &operator[](int i) {
        return items->m_Items[i];
    }

    T &operator[](int i) const {
        return items->m_Items[i];
    }
};

template<typename T>
using List = Il2CppList<T>;

template<typename K, typename V> struct Il2CppDictionary {
    void *klass;
    void *unk1;
    Il2CppArrayT<int **> *table;
    Il2CppArrayT<void **> *linkSlots;
    Il2CppArrayT<K> *keys;
    Il2CppArrayT<V> *values;
    int touchedSlots;
    int emptySlot;
    int size;

    K *getKeys() {
        return keys->getPointer();
    }

    V *getValues() {
        return values->getPointer();
    }

    int getNumKeys() {
        return keys->getLength();
    }

    int getNumValues() {
        return values->getLength();
    }

    int getSize() {
        return size;
    }
};

template<typename K, typename V>
using Dictionary = Il2CppDictionary<K, V>;

