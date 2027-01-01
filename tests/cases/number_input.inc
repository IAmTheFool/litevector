// The number boxes' parser (core/text/number_input.hpp).

TEST_CASE("number input: plain numbers and sums", "[numinput]")
{
    using numinput::evaluate;
    CHECK(evaluate("12") == 12.0);
    CHECK(evaluate("  2.5 ") == 2.5);
    CHECK(evaluate(".5") == 0.5);
    CHECK(evaluate("-4") == -4.0);
    CHECK(evaluate("2+3*4") == 14.0);
    CHECK(evaluate("(2+3)*4") == 20.0);
    CHECK(evaluate("10-4-3") == 3.0);
    CHECK(evaluate("100/4/5") == 5.0);
    CHECK(evaluate("5 - -2") == 7.0);
}

TEST_CASE("number input: units", "[numinput]")
{
    using numinput::evaluate;
    CHECK(evaluate("10px", "px") == 10.0);
    CHECK(evaluate("72pt", "px") == 96.0);
    CHECK(evaluate("6pc", "px") == 96.0);
    CHECK(evaluate("1in", "px") == 96.0);
    CHECK(valueOf(evaluate("25.4mm", "px")) == Catch::Approx(96.0));
    CHECK(valueOf(evaluate("2.54 cm", "px")) == Catch::Approx(96.0));
    CHECK(evaluate("1in+4", "px") == 100.0);
    CHECK(evaluate("2*1in", "px") == 192.0);
    CHECK(evaluate("50%", "%") == 50.0);
    CHECK_FALSE(evaluate("50%", "px"));
    CHECK_FALSE(evaluate("5mm", "%"));
    CHECK_FALSE(evaluate("5mm"));
}

TEST_CASE("number input: what is not a number is refused", "[numinput]")
{
    using numinput::evaluate;
    for (const char* text : {"", " ", "abc", "1+", "*2", "(1", "1)", "()", "1 2", "1/0", "1e5", "0x10", "inf", "nan", "3,5"})
    {
        INFO(text);
        CHECK_FALSE(evaluate(text, "px"));
    }
    CHECK_FALSE(evaluate(std::string(10000, '(') + "1"));
    CHECK_FALSE(evaluate(std::string(10000, '-') + "1"));
    CHECK_FALSE(evaluate(std::string(400, '9')));
}
