#pragma once

// What takes a service's answer piece by piece (Internet::fetch).
class AnswerReader
{
public:
    virtual void feed( const char *text, int length ) = 0;

    // The rest of the answer is not needed.
    virtual bool enough() const { return false; }

protected:
    ~AnswerReader() = default;
};
