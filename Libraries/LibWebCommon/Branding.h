/*
 * Copyright (c) 2026, the Homebird developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

// The name and the identity that Homebird shows to people and to the operating system. These are macros so that they
// join with string literals the way BROWSER_NAME does: PRODUCT_NAME ""sv, @PRODUCT_NAME, "/orca-scripts/" PRODUCT_NAME.
//
// Code names (the Ladybird namespace, LADYBIRD_* variables, widget object names, resource://ladybird) stay as they
// are upstream. BROWSER_NAME in LibWebCommon/Loader/UserAgent.h also stays "Ladybird", as it builds the user agent.
// See Documentation/HomebirdBrandingPlan.md.

// What users see.
#define PRODUCT_NAME "Homebird"

// The reverse-DNS ID of the app. It names the Linux desktop entry and icon, and the macOS and Windows app IDs in
// Meta/CMake/cmake_options.cmake and cpack_project_config.cmake, which must be changed together with this.
#define PRODUCT_APP_ID "org.homebird.Homebird"
