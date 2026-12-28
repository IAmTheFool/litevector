// Inputs on which the stress test (tests/stress) once failed. They are written out
// in full: the random numbers that made them differ from compiler to compiler.

namespace
{
Path anchored(std::vector<Anchor> anchors, bool closed)
{
    Path p;
    p.anchors = std::move(anchors);
    p.closed = closed;
    return p;
}

void requireEveryOperation(const BooleanOperand& a, const BooleanOperand& b)
{
    for (const BooleanOp op : kBooleanOps)
        computed(a, b, op);
}
} // namespace

// Stress pair 22696: the cutting never settled.
TEST_CASE("A curve leaving a corner almost along a line", "[boolean][stress]")
{
    const BooleanOperand a{{anchored({{{30, 30}, {10, 20}, {-10, -20}},{{10, 30}, {}, {}}}, true)}, ShapeFillRule::EvenOdd};
    const BooleanOperand b{{anchored({{{30, 20}, {}, {}},{{0, 30}, {0, 20}, {0, -10}},{{10, 20}, {10, 0}, {-10, 0}},{{30, 0}, {}, {}},{{10, 20}, {}, {}}}, false), anchored({{{20, 0}, {20, 10}, {-10, 20}},{{10, 20}, {}, {}},{{20, 20}, {-20, 0}, {0, 20}}}, true), anchored({{{30, 20}, {}, {}},{{0, 0}, {}, {}},{{30, 20}, {10, 10}, {-20, 20}}}, true)}};
    requireEveryOperation(a, b);
}

// Stress pair 34054: the cutting never settled.
TEST_CASE("A curve ending beside a line it barely leaves", "[boolean][stress]")
{
    const BooleanOperand a{{anchored({{{0, 20}, {-20, 0}, {20, -10}},{{10, 10}, {20, -10}, {20, 20}},{{0, 0}, {}, {}}}, true), anchored({{{20, 10}, {}, {}},{{0, 10}, {-10, -10}, {-10, -10}},{{0, 30}, {}, {}},{{30, 10}, {0, -20}, {-20, 10}},{{10, 20}, {-10, 10}, {-20, 20}}}, true)}};
    const BooleanOperand b{{anchored({{{0, 20}, {0, 0}, {10, 10}},{{0, 10}, {}, {}},{{0, 20}, {-20, 20}, {20, -10}},{{0, 30}, {0, -10}, {0, 10}},{{0, 0}, {}, {}}}, true)}};
    requireEveryOperation(a, b);
}

// Stress pair 35431: the cutting never settled.
TEST_CASE("Sharp corners lying almost along other sides", "[boolean][stress]")
{
    const BooleanOperand a{{anchored({{{10, 20}, {}, {}},{{20, 20}, {}, {}}}, true), anchored({{{0, 30}, {-10, -20}, {10, 0}},{{20, 30}, {}, {}},{{10, 30}, {20, 0}, {10, 0}},{{0, 20}, {-20, 10}, {-10, 10}},{{30, 30}, {}, {}}}, true), anchored({{{20, 10}, {}, {}},{{20, 30}, {}, {}},{{10, 20}, {-20, 10}, {-10, 0}}}, true)}, ShapeFillRule::EvenOdd};
    const BooleanOperand b{{anchored({{{20, 30}, {20, 0}, {0, -20}},{{30, 10}, {10, -20}, {20, 0}}}, false), anchored({{{20, 10}, {}, {}},{{20, 10}, {10, 10}, {-10, 20}}}, true), anchored({{{0, 20}, {}, {}}}, true)}};
    requireEveryOperation(a, b);
}
