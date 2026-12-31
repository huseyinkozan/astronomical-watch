#pragma once

#include <cstddef>

// The watch's texts in English and Turkish (M11; Settings::Language). Every page takes its words
// from here; a change of language restarts the watch, so the pages are built in it once. The
// always-on face keeps the language in its look (minute wakes read no settings). The fonts hold
// ASCII, the degree sign and the Turkish letters (main/Fonts.h, main/AodGlyphs.c). Plain C++.
class Language
{
public:
    enum Id
    {
        English,
        Turkish,
        LanguageCount
    };

    static void set( int language );
    static int current();

    // Weekday 0 is Monday (Dates::weekday); months 1 to 12.
    static const char *dayName( int weekday );       // Monday, Pazartesi
    static const char *shortDay( int weekday );      // Mon, Pzt
    static const char *dayInitials( int weekday );   // Mo, Pt: the calendar's header
    static const char *monthName( int month );       // June, Haziran
    static const char *shortMonth( int month );      // Jun, Haz
    static const char *hijriMonth( int month );      // Muharram, Muharrem
    // The short common name of Messier object `number` (1 to 110), "" without one.
    static const char *messierName( int number );    // Andromeda, Andromeda
    static const char *alarmEvent( int event );      // Alarms::Event: Sunset, Gün batımı
    static const char *animal( int hour );           // the Japanese hour from sunrise on: Rabbit, Tavşan
    static const char *dayLetter( int weekday );     // M, P
    static const char *planet( int planet );         // Corners::Planet: Moon, Ay; "" when unknown

    // The Calendar page (CalendarPages, Calendars).
    enum MonthNames
    {
        HijriMonths,  // the long ones short, to fit beside the calendar's name
        PersianMonths,
        HebrewMonths,
        IndianMonths,
        EthiopianMonths,
        OldTurkishMonths,
        MonthNamesCount
    };
    static const char *calendarMonth( MonthNames names, int month );
    // "10 Meskerem 2020" beside the calendar's `name` in a row of the page, whose 370 px hold 22 letters
    // with a gap: a month too long for it is cut, "10 Meske. 2020".
    static const int CalendarRowLetters = 22;
    static void calendarDate( char *text, size_t size, const char *name, MonthNames names, int day, int month, int year );
    static const char *yearAnimal( int animal );  // 0 the Rat, by their names in the Turkic calendar
    static void elementAnimal( char *text, size_t size, int element, int animal );  // Fire Horse, Ateş Atı
    static const char *folkItem( int item );  // Calendars::FolkItem

    // The time in words to the nearest five minutes, a line each: "Quarter", "to", "eight" / "Sekize", "çeyrek",
    // "var". Returns how many lines, at most three.
    struct TimeWord
    {
        const char *text;
        bool hour;  // names the hour
    };
    static int timeInWords( int hour, int minute, TimeWord words[3] );

    // The table of letters whose lit words are the time. In English to the five minutes before, with a dot
    // for each minute since; in Turkish to the minute, "on dokuz kırk yedi", which needs no endings.
    static const int TableRows = 9;
    static const int TableColumns = 12;
    static const int MaxLitWords = 7;
    struct LitWord
    {
        int row;
        const char *text;
        bool hour;
    };
    static const char *tableRow( int row );
    // Returns how many words are lit; `dots` -1 for none in this language, else 0 to 4 lit.
    static int litWords( int hour, int minute, LitWord words[MaxLitWords], int &dots );

    // A date in the order of the language: "Sunday 21 June" / "21 Haziran Pazar" (weekday < 0:
    // none), "21 June" / "21 Haziran".
    static void longDate( char *text, size_t size, int weekday, int day, int month );

    enum Text
    {
        // Watch face.
        Sunset,
        Sunrise,
        // Settings page.
        ScreenOff,
        AlwaysOnRow,
        DevMode,
        AutoOff,
        OnUsb,
        LanguageRow,
        NightModeRow,
        On,
        Off,
        StayOn,
        TimeoutValue,
        AutoValue,
        Never,
        Seconds,  // "%d s"
        Minutes,  // "%d min"
        // Setup page.
        WifiSetup,
        Network,
        Password,
        NewPassword,
        TimeLeft,  // "%s  %d:%02d left"
        NotStarted,
        InternetRow,
        UpdateNow,
        Updating,   // "%d/%d" and the step's name
        UpdateNetwork,
        UpdateTime,
        UpdateComet,
        UpdatedAt,  // "%d %s %02d:%02d"
        NotUpdated,
        UpdateNoNetwork,
        UpdateWrongPassword,
        UpdateNotJoined,
        UpdateNoAnswer,
        UpdateFailed,
        // What the portal set.
        SetupTitle,
        Place,
        LatLon,
        Zone,
        Offset,
        Change,
        Hijri,
        ClockSet,
        Fixed,
        None,
        NeverSet,
        Crescent,
        // Battery and about.
        Battery,
        OnBattery,
        ChargeTrickle,
        ChargePre,
        ChargeCurrent,
        ChargeVoltage,
        ChargeDone,
        ChargeNone,
        ChargeUnknown,
        License,
        // Brightness box.
        AodNight,
        AodDay,
        BrightnessNight,
        BrightnessDay,
        // Clock page.
        WorldClock,
        Here,
        CitiesHint,
        SameTime,
        Hours,  // "%c%d h"
        Stopwatch,
        RunningSince,  // "running since %s"
        Stopped,
        LapNumber,  // "Lap %d"
        Lap,
        Reset,
        Start,
        Stop,
        Pause,
        Timer,
        AddMinutes,
        TimerEnds,    // "of %d:%02d, ends %s"
        TimerDone,    // "done at %s"
        TimerPaused,  // "of %d:%02d, paused"
        WeekDay,      // "Week %d, day %d"
        DiyanetMethod,
        LocalCrescent,
        Days,
        DaysHint,
        Today,
        InDays,   // "in %d d"
        DaysAgo,  // "%d d ago"
        // Information pages.
        Sun,
        Rise,
        Set,
        Noon,
        Day,
        Now,
        SunsetIn,
        SunriseIn,
        Twilight,
        Dawn,
        Dusk,
        Astronomical,
        Nautical,
        Civil,
        BlueHour,
        Until,
        GoldenHour,
        Equinox,
        Solstice,
        PrayerTimes,
        Imsak,
        PrayerSunrise,
        Dhuhr,
        Asr,
        Maghrib,
        Isha,
        PrayerIn,      // "%s in %s"
        Diyanet,       // "Diyanet, %s"
        DiyanetApprox, // "Diyanet (approx.), %s"
        Moon,
        Lit,
        Tides,
        DarkSky,
        CrescentRow,
        TideSpring,
        TideNeap,
        TideMiddle,
        PhaseNew,
        PhaseWaxingCrescent,
        PhaseFirstQuarter,
        PhaseWaxingGibbous,
        PhaseFull,
        PhaseWaningGibbous,
        PhaseLastQuarter,
        PhaseWaningCrescent,
        CrescentNone,
        CrescentEye,
        CrescentBinoculars,
        CrescentTelescope,
        CrescentHidden,
        SunCompass,
        North,
        CompassHint,  // "Top towards the Sun\nSun %.0f° high, %.0f°"
        SunBelow,
        SunTooHigh,
        Time,
        Local,
        Solar,
        EquationOfTime,
        Ezani,
        Qibla,
        Sidereal,
        WeekAndDay,
        MoonAge,  // "%.1f d"
        // Page names over the stacked pages (StackPage).
        ClockPageName,
        InfoPageName,
        SettingsPageName,
        // Battery part: the time since the charger was unplugged.
        Unplugged,          // "Unplugged %s"
        DurationDayHours,   // "%d d %d h"
        DurationHourMins,   // "%d h %d min"
        JoinCodeHint,       // the QR code part while the setup portal is off
        // Planets page (PlanetPages).
        PlanetsPageName,
        PlanetMercury,
        PlanetVenus,
        PlanetMars,
        PlanetJupiter,
        PlanetSaturn,
        PlanetUranus,
        PlanetNeptune,
        RiseAndSet,
        Distance,
        AstronomicalUnit,
        LightTime,
        EastLetter,
        WestLetter,
        LightHours,
        // Alarms.
        AlarmTitle,
        TapToStop,
        AlarmsPartName,
        AlarmsHint,
        AlarmOn,
        AlarmOff,
        AlarmOnce,
        AlarmDaily,
        AlarmBatteryNote,
        // The launcher: its name, and the parts' names that no part title gives.
        LauncherName,
        PartCalendar,
        PartHijriCalendar,
        PartAbout,
        PartSolarSystem,
        PartSky,
        PartSettings,
        PartMoreSettings,
        PartSetupInfo,
        PartSetup,
        PartQrCode,
        // Tools page (ToolPages) and the observing page's name.
        ToolsPageName,
        ObservingPageName,
        PartTorch,
        PartCounter,
        PartRandom,
        TorchRed,
        TorchAmber,
        TorchWhite,
        TorchSos,
        TorchSosBeep,
        TorchHint,
        PercentValue,   // "%d%%"
        CounterRate,    // "%d/h"
        CounterStep,    // "step %d / %d"
        TargetNone,
        TargetValue,    // "Target %d"
        TargetSteps,
        CounterHint,
        RandomDice,
        RandomCoin,
        CoinHeads,
        CoinTails,
        RandomHint,
        DiceHint,
        BootCounterRow,  // settings page: what BOOT does on the counter
        BootBack,
        // Tools page: calculator and unit converter (ToolPages).
        PartCalculator,
        PartConverter,
        CalcError,
        ConvAngleTime,
        ConvDistance,
        ConvTemperature,
        UnitHourAngle,
        UnitDegrees,
        UnitRadians,
        UnitKilometres,
        UnitAstronomical,
        UnitLightYears,
        UnitParsecs,
        UnitCelsius,
        UnitFahrenheit,
        UnitKelvin,
        HmsValue,       // "%s%dh %dm %ds": the sign, hours, minutes, seconds
        ConvHint,
        // Tools page: spirit level (ToolPages).
        PartLevel,
        LevelModeLevel,
        LevelModeHeight,
        PitchRoll,      // "Pitch %s  Roll %s": the angles with their degree signs
        SlopeValue,     // "Slope %.1f°"
        LevelHint,
        EdgeAltitude,
        SightHeld,
        SightDistance,
        SightHeight,
        SightHint,
        // Observing page: astrolabe (ObservingPages).
        PartAstrolabe,
        AstroDial,
        AstroSun,
        AstroPolaris,
        AstroSundial,
        AstroAnalemma,
        DialHint,
        DialNowHint,
        AlidadeTime,        // "Time %02d:%02d"
        AlidadeLatitude,    // "Latitude %.1f°"
        SunAlidadeHint,
        PolarisHint,
        SolarTimeValue,     // "Solar time %02d:%02d"
        ClockTimeValue,     // "Clock %02d:%02d"
        EquationValue,      // "Eq. time %s%dm %02ds": the sign, minutes, seconds
        DeclinationValue,   // "Declination %.1f°"
        NoonAltitudeValue,  // "Noon altitude %.1f°"
        // Observing page: polar alignment, Milky Way window, deep-sky finder (SkyParts).
        PartPolar,
        PartMilkyWay,
        PartDeepSky,
        PoleStarAt,  // "Polaris at %d:%02d": the reticle clock
        SigmaOctAt,
        HourAngleValue,
        ViewInverted,
        ViewUpright,
        NoLocation,
        MilkyWayTitle,
        WindowTonight,
        WindowHighest,
        NoWindowTonight,
        NotDarkEnough,
        CentreTooLow,
        MoonValue,
        MoonFaintValue,
        MoonDownValue,
        MoonUpValue,
        MoonSetsValue,
        MoonRisesValue,
        NextWindow,  // "Next: %d %s": the day and the short month
        NoNextWindow,
        DeepSkyTitle,
        DeepSkyBest,
        DeepSkyNone,
        // Observing page: eyepieces and night photo (OpticsParts).
        PartEyepiece,
        PartPhoto,
        ScopeValue,
        EyepieceValue,
        NoEyepiece,
        Magnification,
        ExitPupil,
        TrueField,
        LimitMagnitude,
        Resolution,
        EyepieceHint,
        PhotoSharp,
        PhotoNd,
        PhotoTrails,
        Rule500,
        RuleNpf,
        EquivalentFocal,
        NdFactor,
        NdExposure,
        TrailInputs,
        TrailFrames,
        TrailArc,
        PhotoHint,
        DurationMinSec,
        DurationHourMin,
        // Observing page: nautical almanac and aiming (NavParts).
        PartAlmanac,
        PartAiming,
        AlmanacGha,
        AlmanacDec,
        AlmanacSd,
        AlmanacHp,
        AlmanacSha,
        AlmanacNoon,
        AlmanacNoonAltitude,
        AlmanacPass,
        AlmanacHint,
        SouthLetter,  // with North, EastLetter and WestLetter
        AimDish,
        AimPanel,
        AimSatellite,
        AimElevation,
        AimAzimuth,
        AimVariation,
        AimCompass,
        AimSun,
        AimFacingSouth,
        AimFacingNorth,
        AimYearTilt,
        AimDayTilt,
        AimHint,
        // Additions to the information and clock pages (stage 5).
        Turnaround,
        KerahatRow,
        HolyRegaip,  // the religious days in the order of HolyDays::Day, from Regaip
        HolyMirac,
        HolyBerat,
        HolyRamadan,
        HolyKadir,
        HolyRamazanBayrami,
        HolyKurbanBayrami,
        HolyNewYear,
        HolyAshura,
        HolyMevlid,
        HolyInDays,      // "%s in %d d": the name, the days left
        HolyToday,       // "%s today"
        RamadanInDays,   // "Ramadan in %d days"
        RamadanDay,      // "Ramadan day %d"
        Regatta,
        Sync,
        RegattaStart,    // "Start at %s"
        RegattaReady,
        // Tools page: metronome and emergency card (ToolParts).
        PartMetronome,
        PartCard,
        BeatsPerMinute,
        MetronomeCpr,    // the CPR preset's key
        MetronomeHint,
        MetronomeSound,
        MetronomeStops,  // "stops in %d:%02d"
        CardTitle,
        CardName,
        CardBlood,
        CardAllergies,
        CardMedication,
        CardContact,
        // Settings page: factory reset.
        PartReset,
        ResetRow,
        ResetAgain,  // the row's value after the first tap
        ResetInfo,
        // The cycle page (CyclePages).
        CyclePageName,
        PartCycleSpiral,
        PartCycleCalendar,
        PartCycleHistory,
        PartCycleMoon,
        PartPregnancy,
        PartHayiz,
        PartCycleSettings,
        PinTitle,
        PinSet,
        PinAgain,
        PinOld,
        PinWrong,
        PinWait,
        PinSkip,
        PinHint,
        CycleNoTime,
        CycleDay,
        CycleNoPeriod,
        CycleTapToday,
        CycleCarryPad,
        CycleEstimate,
        CycleNormalAdult,
        CycleNormalTeen,
        CycleBleedAdult,
        CycleBleedTeen,
        CycleIrregularYears,
        EntryToday,
        EntryBleeding,
        FlowNone,
        FlowLight,
        FlowMedium,
        FlowHeavy,
        EntryIntercourse,
        EntryMadeUp,
        EntryYes,
        EntryNo,
        EntryOk,
        EntryCancel,
        LegendPast,
        LegendFuture,
        LegendBleeding,
        LegendBleedingEst,
        LegendFertile,
        LegendFertileEst,
        LegendOvulation,
        LegendIntercourse,
        HistoryMean,
        HistorySpread,
        HistoryRegular,
        HistoryIrregular,
        HistoryDays,
        WarnShort,
        WarnLong,
        WarnLongBleeding,
        WarnNoPeriod,
        CycleNoPeriod90, // the spiral's line below the date
        WarnHeavy,
        WarnBetween,
        WarnDoctor,
        WarnDoctorTeen,
        MoonRowText,
        MoonDotText,
        MoonNote,
        PregFertile,
        PregOvulation,
        PregNext,
        PregWarning,
        PregTeen,
        HayizNow,
        HayizIstihaze,
        HayizPurity,
        HayizDayFmt,
        HayizPrayer,
        HayizFasting,
        HayizPrayerNot,
        HayizPrayerYes,
        HayizFastNot,
        HayizFastYes,
        HayizRange,     // "%d-%d days": the shortest and longest hayz
        HayizLeast,
        HayizMakeUp,
        HayizAsk,
        CyclePinRow,
        CycleTeenRow,
        CycleTeenAuto,
        CycleFirstRow,
        CycleEarlierRow,
        CycleDeleteRow,
        CycleChange,
        CycleNotSet,
        CycleClockBack,
        PartTide,
        TideHighRow,
        TideLowRow,
        TideNowRow,
        TideRisingFmt,
        TideFallingFmt,
        TideIntervalRow,
        TideIntervalFmt,
        TideApprox,
        TideNotSet,
        TideSetInPortal,
        TideRises,       // after the height
        TideFalls,
        TideMetresFmt,   // the sign, metres and tenths
        TideNone,
        ShowerDaysFmt,   // the face's icon
        Cancel,          // the list picker's button
        RaiseRow,        // settings: raise to wake
        RaiseLow,
        RaiseMedium,
        RaiseHigh,
        TimerShort,      // the countdown's selector beside "Regatta"
        AimDishShort,    // the aiming part's selector
        AimPanelShort,
        BodyRow,         // the almanac's list of bodies
        CalcRow,         // the night photo's list of calculators
        RaiseTestTitle,  // "Sensitivity: %s"
        RaiseTestPrompt,
        RaiseTestFound,  // "Found (%d)"
        RaiseTestHint,
        RaiseTestOff,
        // The window while PWR is held (PowerOffWindow).
        PoweringOff,
        ReleaseToCancel,
        AlarmWillNotRing,
        PoweredOff,
        ReleaseKey,
        // The time faces (TimeFaces).
        Italian,
        StarTime,
        SetLocation,
        PlanetHourFmt,  // "H: %s", the planet of the hour
        PlanetDayFmt,
        // The calendar page (CalendarPages).
        CalendarPageName,
        PartToday,
        PartAnimals,
        PartPlanetHours,
        PartOldHours,
        PartFolk,
        CalendarHijri,
        CalendarRumi,
        CalendarIran,
        CalendarHebrew,
        CalendarChinese,
        CalendarIndian,
        CalendarEthiopian,
        JulianDayRow,
        ChineseDateFmt,  // the month, then the day
        ChineseLeapFmt,
        TurkicOldRow,
        TurkicNewRow,
        HourRow,
        HoursItalian,
        HoursBabylonian,
        HoursSeasonal,
        HoursJapanese,
        HoursDouble,
        HoursDecimal,
        DayHourFmt,  // an hour of the day from sunrise to sunset
        NightHourFmt,
        DayNumberFmt,
        OldMonthRow,
        FolkToday,
        // The weather page (WeatherPages).
        WeatherPageName,
        WeatherNow,
        WeatherHours,
        WeatherDays,
        WeatherNone,
        WeatherFeels,
        WeatherWind,
        WeatherWindFmt,
        WeatherHumidity,
        WeatherCloud,
        WeatherPressure,
        WeatherRain,
        WeatherMost,
        WeatherNoRain,
        WeatherToday,
        PercentFmt,
        SeaName,
        SeaDays,
        RadarName,
        RadarJoining,  // with PercentFmt after it, as RadarAsking
        RadarAsking,
        RadarHere,
        RadarAtFmt,  // km and one of the eight winds
        RadarDry,
        RadarUnseen,
        RadarFlashAtFmt,  // as RadarAtFmt
        RadarLightning,   // as RadarJoining
        SeaWaveFrom,
        SeaPeriod,
        SeaWater,
        SeaCurrent,
        SeaPeriodFmt,
        SeaCurrentFmt,
        SeaHighestWave,
        // By Sea::State.
        SeaCalm,
        SeaSmooth,
        SeaSlight,
        SeaModerate,
        SeaRough,
        SeaVeryRough,
        AirName,
        AirUv,
        AirFine,
        AirDesert,
        AirPollen,
        AirNoPollen,
        // By Air::Band.
        AirGood,
        AirFair,
        AirModerate,
        AirPoor,
        AirVeryPoor,
        AirExtreme,
        // By Air::Plant.
        PollenAlder,
        PollenBirch,
        PollenGrass,
        PollenMugwort,
        PollenOlive,
        PollenRagweed,
        // By Weather::Kind.
        SkyClear,
        SkyMostlyClear,
        SkyPartlyCloudy,
        SkyOvercast,
        SkyFog,
        SkyDrizzle,
        SkyRain,
        SkySnow,
        SkyShowers,
        SkySnowShowers,
        SkyThunder,
        // By Weather::Hour::direction.
        WindN,
        WindNe,
        WindE,
        WindSe,
        WindS,
        WindSw,
        WindW,
        WindNw,
        // By FaceConfig::ClockType.
        FaceDigital,
        FaceAnalog,
        FaceNoClock,
        FaceDivision,
        FaceCalendar,
        FaceHourglass,
        FaceSandStar,
        FaceSpiral,
        FaceTower,
        FaceDayDial,
        FaceSunStar,
        FaceSunDay,
        FaceFlower,
        FaceRings,
        FaceSunflower,
        FaceBinary,
        FaceWords,
        FaceHex,
        // By FaceConfig::Template.
        FaceLarge,
        FaceFullArcs,
        FaceHalfArcs,
        FaceTwoLines,
        // By FaceConfig::Marks, from ThickShort.
        MarksThickShort,
        MarksThickLong,
        MarksThinShort,
        MarksThinLong,
        MarksDots,
        MarksRound,
        MarksDiamond,
        MarksTriangle,
        MarksZodiac,
        MarksConstellations,
        MarksLatin,
        MarksArabic,
        MarksRoman,
        MarksHex,
        MarksDozenal,
        // What else tells a face from another with the same clock.
        FaceOneHand,
        FaceDigits,
        FaceWholeNumbers,
        FaceLetterTable,
        FaceHijri,
        SkyNewsPageName,
        SkyTonight,
        // By Tonight::Verdict, from Suitable.
        TonightSuitable,
        TonightPartly,
        TonightUnsuitable,
        TonightClearest,
        TonightDark,
        TonightSeeing,
        TonightTransparency,
        TonightNone,
        // By Tonight::Moon: the lit part, then the time.
        MoonDownFmt,
        MoonUpFmt,
        MoonRisesFmt,
        MoonSetsFmt,
        // By Seeing::Grade.
        GradeExcellent,
        GradeGood,
        GradeFair,
        GradePoor,
        IssName,
        IssListName,
        // By Passes::Moment.
        IssAppears,
        IssHighest,
        IssVanishes,
        IssOverhead,
        IssHigh,
        IssLow,
        IssLengthFmt,
        IssMinutesFmt,
        IssNoneDays,
        IssNone,
        IssTomorrow,
        IssTodayShort,
        IssTomorrowShort,
        // The heads of the passes' list.
        IssHeadDay,
        IssHeadTime,
        IssHeadLength,
        IssHeadHeight,
        MagneticName,
        SunFlare,
        SunToday,
        SunYesterday,
        // By the flare's class: up to C, M, X.
        FlareWeak,
        FlareMedium,
        FlareStrong,
        SunGroups,
        SunNumber,
        SunWind,
        SunChance,
        // By SpaceWeather::Level.
        KpQuiet,
        KpActive,
        KpStorm,
        KpSevere,
        KpNow,
        MagneticStorm,
        MagneticRadio,
        MagneticParticles,
        MagneticAurora,
        // By NOAA's scales from 0 to 5.
        ScaleNone,
        ScaleMinor,
        ScaleModerate,
        ScaleStrong,
        ScaleSevere,
        ScaleExtreme,
        RadioNormal,
        // By SpaceWeather::Aurora.
        AuroraNotSeen,
        AuroraOnHorizon,
        AuroraOverhead,
        QuakesName,
        QuakesDaysFmt,
        QuakesNone,
        AsteroidsName,
        AsteroidsInfo,
        AsteroidsNone,
        CometName,
        LaunchesName,
        MeteorShowersName,
        MeteorNightFmt,
        MeteorRate,
        MeteorBest,
        MeteorSource,
        // By MeteorShowers::Shower.
        MeteorQuadrantids,
        MeteorLyrids,
        MeteorEtaAquariids,
        MeteorDeltaAquariids,
        MeteorPerseids,
        MeteorOrionids,
        MeteorLeonids,
        MeteorGeminids,
        MeteorUrsids,
        PartRadio,
        RadioLongWave,
        RadioShortWave,
        RadioLongNight,
        RadioLongDay,
        RadioShortNight,
        RadioShortDay,
        RadioUntilFmt,
        RadioBand,
        RadioNoneNear,
        RadioFmWaiting,
        RadioFmNone,
        RadioStations,
        RadioComputed,
        // By Radio::Country.
        RadioRomania,
        RadioPoland,
        RadioAlgeria,
        RadioMorocco,
        RadioMongolia,
        RadioTurkey,
        RadioMoldova,
        RadioCyprus,
        RadioIran,
        RadioLithuania,
        RadioKuwait,
        RadioChina,
        RadioArmenia,
        RadioOman,
        RadioHungary,
        RadioQatar,
        RadioTajikistan,
        RadioKyrgyzstan,
        RadioSriLanka,
        RadioIndia,
        RadioBenin,
        RadioBonaire,
        RadioKorea,
        RadioJapan,
        RadioAustralia,
        RadioUnitedStates,
        RadioUnitedKingdom,
        RadioEgypt,
        RadioTunisia,
        RadioEswatini,
        RadioVietnam,
        RadioMediumWave,
        RadioOnAir,
        RadioNoneOnAir,
        RadioSpoken,
        TextCount
    };

    static const char *text( Text id );
    // A broadcast's language in three letters, by EiBi's code; a rare one's code itself.
    static const char *radioLanguage( const char *code );
};
