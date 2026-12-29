#include <gurumdds/dds.hpp>

#include "../hello.hpp"

#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>

int main() try {
    dds::domain::DomainParticipant participant{hello::domain};
    dds::topic::Topic<hello::Message> topic{participant, hello::topic};
    dds::pub::Publisher publisher{participant};

    auto qos{publisher.default_writer_qos()};
    qos << dds::core::policy::Reliability::Reliable();
    dds::pub::DataWriter<hello::Message> writer{publisher, topic, qos};

    const auto poll{[&writer] {
        const auto deadline{std::chrono::steady_clock::now() + std::chrono::seconds{hello::timeout}};

        while (writer.publication_matched_status().current_count() == 0) {
            if (std::chrono::steady_clock::now() >= deadline) {
                throw std::runtime_error{"Timed out waiting for a subscriber"};
            }
            std::this_thread::sleep_for(std::chrono::milliseconds{50});
        }
    }};
    poll();

    char text[]{"Hello from PSM C++"};
    const hello::Message message{1, text};
    writer.write(message);
    writer.wait_for_acknowledgments(dds::core::Duration{hello::timeout});

    std::cout << "Sent " << message.id << ": " << message.text << '\n';

    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
