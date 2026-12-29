#include "FaceName.h"

static_assert( Language::FaceLarge - Language::FaceDigital == FaceConfig::ClockTypeCount, "a name per clock" );
static_assert( Language::MarksThickShort - Language::FaceLarge == FaceConfig::TemplateCount, "a name per template" );
static_assert( Language::FaceOneHand - Language::MarksThickShort == FaceConfig::MarksCount - FaceConfig::ThickShort,
               "a name per kind of mark" );

Language::Text FaceName::clock( const FaceConfig::Page &page )
{
    return static_cast<Language::Text>( Language::FaceDigital + page.clock );
}

Language::Text FaceName::detail( const FaceConfig::Page &page )
{
    switch ( page.clock ) {
    case FaceConfig::DigitalClock:
    case FaceConfig::NoClock:
        return static_cast<Language::Text>( Language::FaceLarge + page.layout );
    case FaceConfig::AnalogClock:
        if ( page.flags & FaceConfig::OneHandFlag ) {
            return Language::FaceOneHand;
        }
        if ( page.marks != FaceConfig::NoMarks ) {
            return static_cast<Language::Text>( Language::MarksThickShort + page.marks - FaceConfig::ThickShort );
        }
        return static_cast<Language::Text>( Language::FaceLarge + page.layout );
    case FaceConfig::SunflowerFace:
        return page.flags & ( FaceConfig::DigitRowsFlag | FaceConfig::DigitLineFlag ) ? Language::FaceDigits : Language::TextCount;
    case FaceConfig::BinaryFace:
        return page.flags & FaceConfig::WholeNumbersFlag ? Language::FaceWholeNumbers : Language::TextCount;
    case FaceConfig::WordsFace:
        return page.flags & FaceConfig::LetterTableFlag ? Language::FaceLetterTable : Language::TextCount;
    case FaceConfig::RingsFace:
        return page.flags & FaceConfig::HijriFlag ? Language::FaceHijri : Language::TextCount;
    default:
        return Language::TextCount;
    }
}
