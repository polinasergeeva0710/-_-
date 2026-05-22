#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "generic.h"

// Вспомогательная функция для изменения размера
static bool needToResize(Vector *vector, bool *increase)
{
    if (!vector) {
        return false;
    }
    
    if (vector->size >= vector->capacity) {
        *increase = true;
        return true;
    }
    
    if (vector->capacity > MIN_SIZE && vector->size < vector->capacity / 4) {
        *increase = false;
        return true;
    }
    
    return false;
}

// Определяем увеличивать размер или уменьшать
static int resize(Vector *vector, bool increase)
{
    if (!vector) {
        return -1;
    }
    
    size_t new_capacity;
    
    if (increase) {
        new_capacity = vector->capacity * 2;
        if (new_capacity < MIN_SIZE) {
            new_capacity = MIN_SIZE;
        }
    } else {
        new_capacity = vector->capacity / 2;
        if (new_capacity < MIN_SIZE) {
            new_capacity = MIN_SIZE;
        }
    }
    
    if (new_capacity == vector->capacity) {
        return 0;
    }
    
    void *new_data = realloc(vector->data, new_capacity * vector->elem_size);
    if (!new_data && new_capacity > 0) {
        return -1; 
    }
    
    vector->data = new_data;
    vector->capacity = new_capacity;
    return 0;
}

Vector *createVector(size_t elem_size)
{
    if (elem_size == 0) {
        return NULL;
    }
    
    Vector *vector = (Vector*)malloc(sizeof(Vector));
    if (!vector) {
        return NULL;
    }
    
    vector->elem_size = elem_size;
    vector->size = 0;
    vector->capacity = MIN_SIZE;
    
    vector->data = malloc(MIN_SIZE * elem_size);
    if (!vector->data) {
        free(vector);
        return NULL;
    }
    
    return vector;
}

int appendVectorItem(Vector *vector, void *el)
{
    if (!vector || !el) {
        return -1;
    }
    
    // Проверяем необходимость расширения
    bool increase;
    if (needToResize(vector, &increase) && increase) {
        if (resize(vector, true) != 0) {
            return -1; 
        }
    }
    
    // Копируем элемент в конец
    void *dest = (char*)vector->data + vector->size * vector->elem_size;
    memcpy(dest, el, vector->elem_size);
    vector->size++;
    
    return 0;
}

void *getVectorItem(Vector *vector, size_t index)
{
    if (!vector || index >= vector->size) {
        return NULL;
    }
    
    return (char*)vector->data + index * vector->elem_size;
}

int setVectorItem(Vector *vector, size_t index, void *value)
{
    if (!vector || !value || index >= vector->size) {
        return -1;
    }
    
    void *dest = (char*)vector->data + index * vector->elem_size;
    memcpy(dest, value, vector->elem_size);
    
    return 0;
}

void *popVectorItem(Vector *vector, size_t index)
{
    if (!vector || index >= vector->size) {
        return NULL;
    }
    
    // Создаем копию удаляемого элемента
    void *copy = malloc(vector->elem_size);
    if (!copy) {
        return NULL;
    }
    
    void *source = (char*)vector->data + index * vector->elem_size;
    memcpy(copy, source, vector->elem_size);
    
    // Сдвигаем элементы после удаляемого
    if (index < vector->size - 1) {
        void *dest = (char*)vector->data + index * vector->elem_size;
        void *src = (char*)vector->data + (index + 1) * vector->elem_size;
        size_t bytes_to_move = (vector->size - index - 1) * vector->elem_size;
        memmove(dest, src, bytes_to_move);
    }
    
    vector->size--;
    
    // Проверяем необходимость уменьшения capacity
    bool increase;
    if (needToResize(vector, &increase) && !increase) {
        resize(vector, false);
    }
    
    return copy;
}

long int findVectorItem(Vector *vector, void *value, EqualsFunc cmp)
{
    if (!vector || !value || !cmp || vector->size == 0) {
        return -1;
    }
    
    for (size_t i = 0; i < vector->size; i++) {
        void *current = (char*)vector->data + i * vector->elem_size;
        if (cmp(current, value)) {
            return (long int)i;
        }
    }
    
    return -1;
}

int vectorFree(Vector *vector)
{
    if (!vector) {
        return -1;
    }
    
    if (vector->data) {
        free(vector->data);
    }
    
    free(vector);
    return 0;
}

void *vectorGet(Vector *vector, size_t index) {
    return getVectorItem(vector, index);
}

Vector *createVectorFromArray(void *array, size_t elem_size, size_t count) {
    if (!array || elem_size == 0 || count == 0) {
        return NULL;
    }
    
    Vector *vector = createVector(elem_size);
    if (!vector) {
        return NULL;
    }
    
    // Резервируем достаточно памяти
    if (count > vector->capacity) {
        void *new_data = realloc(vector->data, count * elem_size);
        if (!new_data) {
            vectorFree(vector);
            return NULL;
        }
        vector->data = new_data;
        vector->capacity = count;
    }
    
    // Копируем данные из массива
    memcpy(vector->data, array, count * elem_size);
    vector->size = count;
    
    return vector;
}

size_t getVectorSize(Vector *vector) {
    return vector ? vector->size : 0;
}

void printVector(Vector *vector, void (*printFunc)(const void*)) {
    if (!vector || !printFunc) {
        printf("Vector: [invalid]\n");
        return;
    }
    
    printf("Vector [%zu/%zu]: [", vector->size, vector->capacity);
    for (size_t i = 0; i < vector->size; i++) {
        if (i > 0) printf(", ");
        void *element = (char*)vector->data + i * vector->elem_size;
        printFunc(element);
    }
    printf("]\n");
}