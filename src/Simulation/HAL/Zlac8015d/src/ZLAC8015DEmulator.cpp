#include <zlac8015d/ZLAC8015DEmulator.hpp>
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace HitchHike::Simulation
{
using Result = ZLAC8015DEmulator::Result;

ZLAC8015DEmulator::ZLAC8015DEmulator(unsigned countsPerRevolution)
  : countsPerRevolution(countsPerRevolution)
{
  if (!countsPerRevolution)
    throw std::invalid_argument("Encoder counts per revolution must be positive");
}

void ZLAC8015DEmulator::Reset()
{
  *this = ZLAC8015DEmulator(countsPerRevolution);
}

Result ZLAC8015DEmulator::Write(std::uint16_t address, std::span<const std::uint16_t> words)
{
  if (words.empty() || words.size() > 65536u - address)
    return Result::InvalidValue;
  auto next = *this;
  unsigned index = address;
  for (auto word : words)
  {
    auto result = next.WriteOne(index++, word);
    if (result != Result::Ok)
      return result;
  }
  *this = next;
  return Result::Ok;
}

Result ZLAC8015DEmulator::WriteOne(unsigned address, std::uint16_t word)
{
  if (address == 0x200D)
  {
    if (word != 3)
      return word <= 4 ? Result::UnsupportedMode : Result::InvalidValue;
    mode = word;
  }
  else if (address == 0x200E)
  {
    switch (word)
    {
      case 5:
      case 7:
        state = word == 5 ? DriveState::QuickStopped : DriveState::Stopped;
        for (auto& command : commands)
          command.targetRpm = 0;
        break;
      case 6: break; // No modeled faults; do not change drive state.
      case 8:
        if (mode != 3)
          return Result::InvalidState;
        state = DriveState::Enabled;
        break;
      default: return Result::InvalidValue;
    }
    control = word;
  }
  else if (address >= 0x2080 && address <= 0x2085)
  {
    if (word > 32767)
      return Result::InvalidValue;
    auto& command = commands[address % 2];
    if (address <= 0x2081) command.accelerationMs = word;
    else if (address <= 0x2083) command.decelerationMs = word;
    else command.quickStopMs = word;
  }
  else if (address == 0x2088 || address == 0x2089)
  {
    int rpm = static_cast<std::int16_t>(word);
    if (std::abs(rpm) > 3000)
      return Result::InvalidValue;
    if (state != DriveState::Enabled)
      return Result::InvalidState;
    commands[address - 0x2088].targetRpm = rpm;
  }
  else if (address >= 0x20A7 && address <= 0x20AC)
    return Result::ReadOnly;
  else
    return Result::UnknownRegister;
  return Result::Ok;
}

Result ZLAC8015DEmulator::Read(std::uint16_t address, std::span<std::uint16_t> words,
                               const std::array<Measurement, 2>& measured) const
{
  if (words.empty() || words.size() > 65536u - address)
    return Result::InvalidValue;
  std::vector<std::uint16_t> response;
  unsigned index = address;
  for (std::size_t i = 0; i < words.size(); ++i)
  {
    std::uint16_t word{};
    auto result = ReadOne(index++, word, measured);
    if (result != Result::Ok)
      return result;
    response.push_back(word);
  }
  std::copy(response.begin(), response.end(), words.begin());
  return Result::Ok;
}

Result ZLAC8015DEmulator::ReadOne(unsigned address, std::uint16_t& word,
                                  const std::array<Measurement, 2>& measured) const
{
  const auto& command = commands[address % 2];
  constexpr double turn = 2 * std::numbers::pi;
  switch (address)
  {
    case 0x200D: word = mode; break;
    case 0x200E: word = control; break;
    case 0x2080: case 0x2081: word = command.accelerationMs; break;
    case 0x2082: case 0x2083: word = command.decelerationMs; break;
    case 0x2084: case 0x2085: word = command.quickStopMs; break;
    case 0x2088: case 0x2089: word = command.targetRpm; break;
    case 0x20AB: case 0x20AC:
    {
      double speed = std::round(measured[address - 0x20AB].velocityRadPerSec / turn * 600);
      if (!(speed >= -32768 && speed <= 32767))
        return Result::InvalidValue;
      word = static_cast<std::int16_t>(speed);
      break;
    }
    case 0x20A7: case 0x20A8: case 0x20A9: case 0x20AA:
    {
      unsigned offset = address - 0x20A7;
      double counts = std::round(measured[offset / 2].positionRad / turn * countsPerRevolution);
      if (!(counts >= -2147483647 && counts <= 2147483647))
        return Result::InvalidValue;
      auto bits = static_cast<std::uint32_t>(static_cast<std::int32_t>(counts));
      word = static_cast<std::uint16_t>(offset % 2 ? bits : bits >> 16);
      break;
    }
    default: return Result::UnknownRegister;
  }
  return Result::Ok;
}
}
