#include <ql/quantlib.hpp>

#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace QuantLib;

namespace {

struct Config {
  std::vector<Size> steps = {101, 251, 501};
};

std::vector<Size> parseSteps(const std::string &csv) {
  std::vector<Size> result;
  std::stringstream ss(csv);
  std::string token;

  while (std::getline(ss, token, ',')) {
    if (token.empty()) {
      continue;
    }
    const auto parsed = std::stoul(token);
    if (parsed < 1) {
      throw std::invalid_argument("step count must be >= 1");
    }
    result.push_back(static_cast<Size>(parsed));
  }

  if (result.empty()) {
    throw std::invalid_argument("no valid steps parsed");
  }
  return result;
}

Config parseArgs(int argc, char *argv[]) {
  Config cfg;

  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg.rfind("--steps=", 0) == 0) {
      cfg.steps = parseSteps(arg.substr(std::string("--steps=").size()));
      continue;
    }

    if (arg == "--help" || arg == "-h") {
      std::cout
          << "Generate BinomialVanillaEngine American-option reference outputs "
             "as CSV.\n"
          << "Usage:\n"
          << "  binomial_vanilla_reference_outputs [--steps=101,251,501]\n";
      std::exit(0);
    }

    throw std::invalid_argument("unknown argument: " + arg);
  }

  return cfg;
}

struct Scenario {
  std::size_t id;
  Option::Type optionType;
  Real spot;
  Real strike;
  Volatility volatility;
  Natural maturityDays;
};

std::vector<Scenario> buildScenarios() {
  std::vector<Scenario> scenarios;
  const std::vector<Option::Type> optionTypes = {Option::Call, Option::Put};
  const std::vector<Real> spots = {80.0, 100.0, 120.0};
  const std::vector<Real> strikes = {90.0, 100.0, 110.0};
  const std::vector<Volatility> volatilities = {0.10, 0.20, 0.40};
  const std::vector<Natural> maturities = {30, 180, 365};

  std::size_t id = 0;
  for (const auto optionType : optionTypes) {
    for (const Real spot : spots) {
      for (const Real strike : strikes) {
        for (const Volatility vol : volatilities) {
          for (const Natural maturityDays : maturities) {
            scenarios.push_back({id++, optionType, spot, strike, vol,
                                 maturityDays});
          }
        }
      }
    }
  }

  return scenarios;
}

std::string optionTypeLabel(Option::Type optionType) {
  return optionType == Option::Call ? "call" : "put";
}

template <class BinomialTree>
Real priceScenario(const Scenario &scenario, Size timeSteps, const Date &evalDate,
                   const Handle<YieldTermStructure> &riskFreeCurve,
                   const Handle<YieldTermStructure> &dividendCurve,
                   const DayCounter &dayCounter, const Calendar &calendar) {
  auto spot = ext::make_shared<SimpleQuote>(scenario.spot);
  auto volatility = ext::make_shared<SimpleQuote>(scenario.volatility);

  const Date maturity =
      calendar.advance(evalDate, static_cast<Integer>(scenario.maturityDays),
                       Days);

  const Handle<BlackVolTermStructure> volCurve(ext::make_shared<BlackConstantVol>(
      evalDate, calendar, Handle<Quote>(volatility), dayCounter));
  auto process = ext::make_shared<BlackScholesMertonProcess>(
      Handle<Quote>(spot), dividendCurve, riskFreeCurve, volCurve);

  auto payoff = ext::make_shared<PlainVanillaPayoff>(scenario.optionType,
                                                     scenario.strike);
  auto exercise = ext::make_shared<AmericanExercise>(evalDate, maturity);
  VanillaOption option(payoff, exercise);
  option.setPricingEngine(ext::make_shared<BinomialVanillaEngine<BinomialTree>>(
      process, timeSteps));
  return option.NPV();
}

template <class BinomialTree>
void emitTreeData(const std::string &treeName, const std::vector<Scenario> &scenarios,
                  const std::vector<Size> &steps, const Date &evalDate,
                  const Handle<YieldTermStructure> &riskFreeCurve,
                  const Handle<YieldTermStructure> &dividendCurve,
                  const DayCounter &dayCounter, const Calendar &calendar) {
  for (const auto &scenario : scenarios) {
    for (const auto stepCount : steps) {
      const Real npv = priceScenario<BinomialTree>(
          scenario, stepCount, evalDate, riskFreeCurve, dividendCurve,
          dayCounter, calendar);

      std::cout << scenario.id << "," << treeName << ",american,"
                << optionTypeLabel(scenario.optionType) << "," << stepCount
                << "," << std::fixed << std::setprecision(2) << scenario.spot
                << "," << scenario.strike << "," << scenario.maturityDays << ","
                << std::setprecision(6) << 0.02 << "," << 0.01 << ","
                << scenario.volatility << "," << std::setprecision(10) << npv
                << "\n";
    }
  }
}

} // namespace

int main(int argc, char *argv[]) {
  try {
    const Config cfg = parseArgs(argc, argv);

    const Date evalDate(12, February, 2026);
    Settings::instance().evaluationDate() = evalDate;

    const DayCounter dayCounter = Actual365Fixed();
    const Calendar calendar = TARGET();
    const auto riskFree = ext::make_shared<SimpleQuote>(0.02);
    const auto dividend = ext::make_shared<SimpleQuote>(0.01);

    const Handle<YieldTermStructure> riskFreeCurve(ext::make_shared<FlatForward>(
        evalDate, Handle<Quote>(riskFree), dayCounter));
    const Handle<YieldTermStructure> dividendCurve(ext::make_shared<FlatForward>(
        evalDate, Handle<Quote>(dividend), dayCounter));

    const auto scenarios = buildScenarios();

    std::cout << "case_id,tree,exercise,option_type,steps,spot,strike,"
                 "maturity_days,risk_free,dividend,volatility,npv\n";

    emitTreeData<CoxRossRubinstein>("CoxRossRubinstein", scenarios, cfg.steps,
                                    evalDate, riskFreeCurve, dividendCurve,
                                    dayCounter, calendar);
    emitTreeData<JarrowRudd>("JarrowRudd", scenarios, cfg.steps, evalDate,
                             riskFreeCurve, dividendCurve, dayCounter, calendar);
    emitTreeData<LeisenReimer>("LeisenReimer", scenarios, cfg.steps, evalDate,
                               riskFreeCurve, dividendCurve, dayCounter,
                               calendar);
  } catch (const std::exception &ex) {
    std::cerr << "error: " << ex.what() << "\n";
    return 1;
  }

  return 0;
}
