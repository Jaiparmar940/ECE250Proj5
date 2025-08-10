#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <limits.h>

#define MEMORY_SIZE (16 * 1024 * 1024) // 16MB

typedef struct {
    unsigned int tag;
    bool valid;
    int lru_counter;
} CacheBlock;

CacheBlock *cache;
unsigned char memory[MEMORY_SIZE];
int cacheSizeKB, associativity, blockSize, numSets, numBlocks;

void initializeCache();
void processOperation(const char *operation, unsigned int address, int size, unsigned int value);
unsigned int getSetIndex(unsigned int address);
unsigned int getTag(unsigned int address);
void accessCache(const char *operation, unsigned int address, int size, unsigned int value);
int findLRUBlock(int setIndex);
void updateLRU(int setIndex, int blockIndex);

int main(int argc, char *argv[]) {
    if (argc != 5) {
        printf("Usage: ./cachesim <trace-file> <cache-size-kB> <associativity> <block-size>\n");
        return 1;
    }

    char *traceFile = argv[1];
    cacheSizeKB = atoi(argv[2]);
    associativity = atoi(argv[3]);
    blockSize = atoi(argv[4]);

    numBlocks = (cacheSizeKB * 1024) / blockSize;
    numSets = numBlocks / associativity;

    initializeCache();
    for (int i = 0; i < MEMORY_SIZE; i++) memory[i] = 0;

    FILE *file = fopen(traceFile, "r");

    char operation[6];
    unsigned int address;
    int size;
    unsigned int value;

    while (fscanf(file, "%s %x %d %x", operation, &address, &size, &value) != EOF) {
        processOperation(operation, address, size, value);
    }

    fclose(file);
    free(cache);
    return 0;
}

void writeToMemory(unsigned int address, int size, unsigned int value) {
    for (int i = 0; i < size; i++) {
        int byteIndex = size - 1 - i;
        unsigned char byteValue = (value >> (8 * byteIndex)) & 0xFF;
        if (address + i < MEMORY_SIZE) {
            memory[address + i] = byteValue;
        }
    }
}


unsigned int readFromMemory(unsigned int address, int size) {
    unsigned int value = 0;
    for (int i = 0; i < size; i++) {
        if (address + i < MEMORY_SIZE) {
            value = (value << 8) | memory[address + i];
        }
    }
    return value;
}

void printCacheBlockValue(unsigned int blockStartAddress, unsigned int address, int size) {
    unsigned int offset = address - blockStartAddress;
    unsigned int value = readFromMemory(blockStartAddress, blockSize);
    unsigned int mask = (1 << (8 * size)) - 1;
    value = (value >> (8 * (blockSize - offset - size))) & mask;
    printf("%02x", value);
}

int getOffsetBits() {
    int offsetBits = 0;
    while ((1 << offsetBits) < blockSize) offsetBits++;
    return offsetBits;
}

void initializeCache() {
   cache = (CacheBlock *)malloc(numSets * associativity * sizeof(CacheBlock));
   if (cache == NULL) {
       perror("Failed to allocate memory for cache");
       exit(1);
   }

   for (int i = 0; i < numSets; i++) {
       for (int j = 0; j < associativity; j++) {
           int index = i * associativity + j;
           cache[index].valid = false;
           cache[index].lru_counter = j;  // Initialize LRU counter in a sequential order
           cache[index].tag = 0;
       }
   }
}

void processOperation(const char *operation, unsigned int address, int size, unsigned int value) {
    accessCache(operation, address, size, value);
}

unsigned int getSetIndex(unsigned int address) {
    int offsetBits = 0;
    while ((1 << offsetBits) < blockSize) offsetBits++;
    int setBits = 0;
    while ((1 << setBits) < numSets) setBits++;
    return (address >> offsetBits) & ((1 << setBits) - 1);
}

unsigned int getTag(unsigned int address) {
    int offsetBits = 0;
    while ((1 << offsetBits) < blockSize) offsetBits++;
    int setBits = 0;
    while ((1 << setBits) < numSets) setBits++;
    return address >> (offsetBits + setBits);
}

void accessCache(const char *operation, unsigned int address, int size, unsigned int value) {
   unsigned int setIndex = getSetIndex(address);
   unsigned int tag = getTag(address);

   bool hit = false;
   int cacheIndex = setIndex * associativity;
   int lruBlock = findLRUBlock(setIndex);

   for (int i = 0; i < associativity; i++) {
       if (cache[cacheIndex + i].valid && cache[cacheIndex + i].tag == tag) {
           hit = true;
           updateLRU(setIndex, i);
           printf("%s 0x%x hit ", operation, address);
           if (operation[0] == 'l') {
               unsigned int value = readFromMemory(address, size);
               printf("%0*x", size * 2, value);
           } else {
               writeToMemory(address, size, value);
           }
           printf("\n");
           break;
       }
   }

   if (!hit) {
       printf("%s 0x%x miss ", operation, address);
       cache[cacheIndex + lruBlock].tag = tag;
       cache[cacheIndex + lruBlock].valid = true;
       updateLRU(setIndex, lruBlock);
       if (operation[0] == 'l') {
           unsigned int value = readFromMemory(address, size);
           printf("%0*x", size * 2, value);
       } else {
           writeToMemory(address, size, value);
       }
       printf("\n");
   }
}


int findLRUBlock(int setIndex) {
    int lruBlock = 0;
    int minLRU = cache[setIndex * associativity].lru_counter;
    for (int i = 1; i < associativity; i++) {
        if (cache[setIndex * associativity + i].lru_counter < minLRU) {
            lruBlock = i;
            minLRU = cache[setIndex * associativity + i].lru_counter;
        }
    }
    return lruBlock;
}

void updateLRU(int setIndex, int blockIndex) {
    int currentLRU = cache[setIndex * associativity + blockIndex].lru_counter;
    for (int i = 0; i < associativity; i++) {
        if (cache[setIndex * associativity + i].lru_counter > currentLRU) {
            cache[setIndex * associativity + i].lru_counter--;
        }
    }
    cache[setIndex * associativity + blockIndex].lru_counter = associativity - 1;
}
