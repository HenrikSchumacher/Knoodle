#pragma once

// Make sure to put the following files onto the search path:
//      "./submodules/Min-Cost-Flow-Class/OPTUtils/",
//      "./submodules/Min-Cost-Flow-Class/MCFClass/",
//      "./submodules/Min-Cost-Flow-Class/MCFSimplex",
//      "./submodules/Min-Cost-Flow-Class/RelaxIV"


#ifndef KNOODLE_HPP
    #define KNOODLE_HPP
#endif

#ifdef KNOODLE_USE_BOOST_UNORDERED
    #ifndef TOOLS_USE_BOOST_UNORDERED
        #define TOOLS_USE_BOOST_UNORDERED
    #endif
#endif


#include <cfenv>

#include "deps/pcg-cpp/include/pcg_random.hpp"

#include "submodules/Tensors/Tensors.hpp"
#include "submodules/Tensors/submodules/Tools/Oriented2D.hpp"

namespace Knoodle
{
    using namespace Tensors;
    using namespace Tools;
    
    using Tools::ToString;
    
    // Forward declarions
    template<IntQ> class PlanarDiagram;
    template<IntQ> class PlanarDiagramComplex;
}

#include "src/Types.hpp"
#include "src/Debugging.hpp"

#include "src/Link.hpp"

#include "src/CompleteBinaryTree.hpp"
#include "src/AABBTree.hpp"

#include "src/Intersection.hpp"

#include "src/WideInt.hpp"   // Used in Prosector classes.
#include "src/LinkEmbedding_Int/EdgeCrossing.hpp"
#include "src/Prosector_Int.hpp"
#include "src/LinkEmbedding_Int.hpp"
#include "src/LinkEmbedding.hpp"

// The old cruft. Will be removed soon.
#include "legacy/Prosector_Float.hpp"
#include "legacy/LinkEmbedding_Float.hpp"
#include "legacy/KnotEmbedding_Float.hpp" // Like LinkEmbedding_Float, only for knots. A bit more efficient this way.


#include "src/MultiGraphBase.hpp"
#include "src/MultiGraph.hpp"
#include "src/MultiDiGraph.hpp"

#include "src/Binarizer.hpp"

namespace Knoodle
{
    // Forward declarations. Best to keep this list as short as possible. (Somewhat annoying to maintain.)
    
    template<IntQ Int> class PlanarDiagram;
    template<IntQ Int> class PlanarDiagramComplex;

    // Test-only harness that compares `OrthoDecorate::AfterDiagram` against
    // `PassSimplifier::Reroute` on the same pass move. Defined in
    // `test/pass_oracle.hpp`, never in a shipped translation unit; the friend
    // declaration in `PassSimplifier` is what it exists for. Henrik approved
    // the access 2026-08-12 -- see handoff/reroute-arc-label-aliasing/.
    template<IntQ Int> class PassOracle;
    template<FloatQ Real, IntQ Int> class Reapr;
    template<typename PD_T> class OrthoDraw;

    // Defined downstream (middlestrands project), not in this tree. Declared
    // here only so PlanarDiagram/PlanarDiagramComplex can befriend it; an
    // undefined class template that is never instantiated costs nothing.
    // See handoff/middle-strand-simplifier-friend-access/.
    template<IntQ Int> class MiddleStrandSimplifier;
}

#include "src/PlanarDiagramComplex/LoopRemover.hpp"
#include "src/PlanarDiagramComplex/ArcSimplifier.hpp"
#include "src/PlanarDiagramComplex/PassSimplifier.hpp"

#include "src/PlanarDiagram.hpp"
#include "src/PlanarDiagramComplex.hpp"

// Not included here, to keep compile times down; include them after this file
// where they are used: src/PassDescriptor.hpp, src/MoveTrace.hpp,
// src/OrthoDecorate.hpp (the last pulls in PassDescriptor.hpp).

#include "src/OrthoDraw.hpp"
#include "src/Reapr.hpp"

#include "src/KnotInvariants/AlexanderStrandMatrix.hpp"
#include "src/KnotInvariants/AlexanderFaceMatrix.hpp"

#ifdef KNOODLE_USE_UMFPACK
#include "src/KnotInvariants/Alexander_UMFPACK.hpp"
#endif

//
//#include "src/Seifert.hpp"    // TODO: Needs debugging.

#include "src/Link_3D.hpp"
#include "src/LinearHomotopy_3D.hpp"

#include "src/ActionAngleSampler.hpp"
#include "src/ConformalBarycenterSampler.hpp"

#include "src/Klut.hpp"


#include "src/KnotInvariants/LaurentPolynomial.hpp"
