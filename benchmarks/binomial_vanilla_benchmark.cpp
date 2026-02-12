#include <ql/quantlib.hpp>

#include <chrono>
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
  std::size_t iterations = 15000;
  std::size_t warmup = 1000;
  std::vector<Size> steps = {128, 256, 512, 1024, 2048};
};

std::vector<Size> parseSteps(const std::string &csv) {
  std::vector<Size> result;
  std::stringstream ss(csv);
  std::string item;

  while (std::getline(ss, item, ',')) {
    if (item.empty()) {
      continue;
    }
    const auto parsed = std::stoul(item);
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
    if (arg.rfind("--iterations=", 0) == 0) {
      cfg.iterations =
          std::stoull(arg.substr(std::string("--iterations=").size()));
      continue;
    }
    if (arg.rfind("--warmup=", 0) == 0) {
      cfg.warmup = std::stoull(arg.substr(std::string("--warmup=").size()));
      continue;
    }
    if (arg.rfind("--steps=", 0) == 0) {
      cfg.steps = parseSteps(arg.substr(std::string("--steps=").size()));
      continue;
    }
    if (arg == "--help" || arg == "-h") {
      std::cout << "BinomialVanillaEngine benchmark (American options)\n"
                << "Usage:\n"
                << "  binomial_vanilla_benchmark [--iterations=N] [--warmup=N] "
                   "[--steps=a,b,c]\n";
      std::exit(0);
    }
    throw std::invalid_argument("unknown argument: " + arg);
  }

  if (cfg.iterations == 0) {
    throw std::invalid_argument("iterations must be > 0");
  }
  return cfg;
}

template <class BinomialTree>
double runOneBenchmark(Size timeSteps, const Config &cfg) {
  const Date evalDate(12, February, 2026);
  Settings::instance().evaluationDate() = evalDate;

  auto spot = ext::make_shared<SimpleQuote>(100.0);
  auto riskFree = ext::make_shared<SimpleQuote>(0.02);
  auto dividend = ext::make_shared<SimpleQuote>(0.00);
  auto volatility = ext::make_shared<SimpleQuote>(0.20);

  const DayCounter dayCounter = Actual365Fixed();
  const Calendar calendar = TARGET();
  const Date maturity = calendar.advance(evalDate, 1, Years);

  const Handle<Quote> spotHandle(spot);
  const Handle<YieldTermStructure> riskFreeCurve(ext::make_shared<FlatForward>(
      evalDate, Handle<Quote>(riskFree), dayCounter));
  const Handle<YieldTermStructure> dividendCurve(ext::make_shared<FlatForward>(
      evalDate, Handle<Quote>(dividend), dayCounter));
  const Handle<BlackVolTermStructure> volCurve(
      ext::make_shared<BlackConstantVol>(
          evalDate, calendar, Handle<Quote>(volatility), dayCounter));

  auto process = ext::make_shared<BlackScholesMertonProcess>(
      spotHandle, dividendCurve, riskFreeCurve, volCurve);
  auto payoff = ext::make_shared<PlainVanillaPayoff>(Option::Call, 100.0);
  auto exercise = ext::make_shared<AmericanExercise>(evalDate, maturity);

  VanillaOption option(payoff, exercise);
  option.setPricingEngine(ext::make_shared<BinomialVanillaEngine<BinomialTree>>(
      process, timeSteps));

  volatile double sink = 0.0;

  for (std::size_t i = 0; i < cfg.warmup; ++i) {
    spot->setValue(90.0 + 0.02 * static_cast<double>(i % 1000));
    sink += option.NPV();
  }

  const auto start = std::chrono::steady_clock::now();
  for (std::size_t i = 0; i < cfg.iterations; ++i) {
    spot->setValue(90.0 + 0.02 * static_cast<double>(i % 1000));
    sink += option.NPV();
  }
  const auto stop = std::chrono::steady_clock::now();
  const std::chrono::duration<double> elapsed = stop - start;

  if (sink == 0.0) {
    std::cerr << "ignore: " << sink << '\n';
  }

  return elapsed.count();
}

template <class BinomialTree>
void runFamily(const std::string &treeName, const Config &cfg) {
  std::cout << "\nTree: " << treeName << "\n";
  std::cout << "steps,iterations,total_seconds,ns_per_price\n";
  for (const Size stepCount : cfg.steps) {
    const double seconds = runOneBenchmark<BinomialTree>(stepCount, cfg);
    const double nsPerPrice =
        (seconds / static_cast<double>(cfg.iterations)) * 1.0e9;
    std::cout << stepCount << "," << cfg.iterations << "," << std::fixed
              << std::setprecision(6) << seconds << "," << std::setprecision(2)
              << nsPerPrice << "\n";
  }
}

} // namespace

int main(int argc, char *argv[]) {
  try {
    const Config cfg = parseArgs(argc, argv);

    std::cout << "BinomialVanillaEngine microbenchmark (American options)\n";
    std::cout << "warmup=" << cfg.warmup << ", iterations=" << cfg.iterations
              << "\n";

    runFamily<CoxRossRubinstein>("CoxRossRubinstein", cfg);
    runFamily<JarrowRudd>("JarrowRudd", cfg);
    runFamily<LeisenReimer>("LeisenReimer", cfg);
  } catch (const std::exception &ex) {
    std::cerr << "error: " << ex.what() << "\n";
    return 1;
  }

  return 0;
}
