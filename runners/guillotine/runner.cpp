#include <guillotine.h>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using Bytes = std::vector<uint8_t>;
using Result = std::unique_ptr<EvmResult, decltype(&guillotine_free_result)>;

Bytes decode(const std::string& hex) {
    const size_t start = hex.rfind("0x", 0) == 0 ? 2 : 0;
    if ((hex.size() - start) % 2) throw std::invalid_argument("odd-length hex input");
    Bytes bytes;
    for (size_t i = start; i < hex.size(); i += 2) {
        uint8_t byte;
        auto end = hex.data() + i + 2;
        auto parsed = std::from_chars(end - 2, end, byte, 16);
        if (parsed.ec != std::errc{} || parsed.ptr != end) throw std::invalid_argument("invalid hex input");
        bytes.push_back(byte);
    }
    return bytes;
}

void check(const Result& result) {
    if (!result || !result->success)
        throw std::runtime_error(result && result->error_message ? result->error_message : "execution failed");
}

int main(int argc, char** argv) try {
    std::string path, data;
    unsigned runs = 0;
    bool have_data = false;
    for (int i = 1; i < argc; i += 2) {
        if (i + 1 == argc) throw std::invalid_argument("option needs a value");
        const std::string option = argv[i], value = argv[i+1];
        if (option == "--contract-code-path") path = value;
        else if (option == "--calldata") { data = value; have_data = true; }
        else if (option == "--num-runs") {
            auto end = value.data() + value.size();
            auto parsed = std::from_chars(value.data(), end, runs);
            if (parsed.ec != std::errc{} || parsed.ptr != end) throw std::invalid_argument("invalid run count");
        } else throw std::invalid_argument("unknown option: " + option);
    }
    std::ifstream file(path);
    std::string hex, trailing;
    if (!have_data || runs == 0 || !(file >> hex) || file >> trailing)
        throw std::invalid_argument("expected contract file, calldata and positive run count");
    const Bytes code = decode(hex), input = decode(data);
    BlockInfoFFI block{};
    block.chain_id = 1;
    block.gas_limit = 10000000000ULL;
    guillotine_init();
    std::unique_ptr<EvmHandle, decltype(&guillotine_evm_destroy)> vm(
        guillotine_evm_create_with_fork(&block, GUILLOTINE_FORK_CANCUN), guillotine_evm_destroy);
    if (!vm) throw std::runtime_error("could not create VM");
    CallParams msg{};
    msg.gas = block.gas_limit;
    msg.caller[0] = 0x10;
    msg.caller[19] = 1;
    msg.call_type = GUILLOTINE_CREATE;
    msg.input = code.data();
    msg.input_len = code.size();
    Result deployed(guillotine_call(vm.get(), &msg), guillotine_free_result);
    check(deployed);
    if (!deployed->has_created_address) throw std::runtime_error("missing deployed address");
    std::copy_n(deployed->created_address, 20, msg.to);
    msg.call_type = GUILLOTINE_CALL;
    msg.input = input.data();
    msg.input_len = input.size();
    for (unsigned i = 0; i < runs; ++i) {
        const auto start = std::chrono::steady_clock::now();
        Result result(guillotine_simulate(vm.get(), &msg), guillotine_free_result);
        const auto stop = std::chrono::steady_clock::now();
        check(result);
        std::cout << std::setprecision(12) << std::chrono::duration<double, std::milli>(stop-start).count() << '\n';
    }
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
