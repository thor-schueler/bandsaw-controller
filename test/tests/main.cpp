// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest.h>
#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv)
{
    doctest::Context context(argc, argv);
    const int result = context.run();
    fflush(nullptr);
    std::_Exit(result);                     // the tasks of the firmware never end, so do not wait for them
}
