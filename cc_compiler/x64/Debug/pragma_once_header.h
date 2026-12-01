#pragma once

#define PRAGMA_ONCE_MAGIC 42

struct PragmaOnceStruct {
    int id;
    int value;
};

int pragma_once_global = 77;
