#include <gurumdds/dds.hpp>

#include "../hello.hpp"

#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>

int main() try {
    dds::domain::DomainParticipant participant{hello::domain};
    dds::topic::Topic<hello::Message> topic{participant, hello::topic};
    dds::sub::Subscriber subscriber{participant};

    auto qos{subscriber.default_datareader_qos()};
    qos << dds::core::policy::Reliability::Reliable();
    dds::sub::DataReader<hello::Message> reader{subscriber, topic, qos};

    const auto poll{[&reader] {
        const auto deadline{std::chrono::steady_clock::now() + std::chrono::seconds{hello::timeout}};

        while (true) {
            if (const auto samples{reader.take()}; samples.length() > 0) {
                for (const auto& sample : samples) {
                    if (sample.info().valid()) {
                        const auto& message{sample.data()};
                        std::cout << "Received " << message.id << ": " << message.text << '\n';
                        return;
                    }
                }
            }

            if (std::chrono::steady_clock::now() >= deadline) {
                throw std::runtime_error{"Timed out waiting for a sample"};
            }
            std::this_thread::sleep_for(std::chrono::milliseconds{50});
        }
    }};
    poll();

    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
