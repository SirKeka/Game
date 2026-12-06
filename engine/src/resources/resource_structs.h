#pragma once
#include "defines.h"

enum class ResourceState : u8 
{
    Undefined, 
    Created,
    Initialized,
    Loading,
    Loaded
};