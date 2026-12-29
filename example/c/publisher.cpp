#include "../hello.hpp"

#include <stdio.h>

int main() {
    int result{1};
    dds_DomainParticipantFactory* factory{dds_DomainParticipantFactory_get_instance()};
    dds_DomainParticipant* participant{nullptr};
    dds_TypeSupport* support{nullptr};
    const char* name{nullptr};
    dds_Topic* topic{nullptr};
    dds_Publisher* publisher{nullptr};
    dds_DataWriter* writer{nullptr};
    dds_DataWriterQos qos{dds_DATAWRITER_QOS_DEFAULT};
    dds_PublicationMatchedStatus status{};
    const dds_Time_t delay{0, 100000000};
    const dds_Duration_t timeout{hello::timeout, 0};
    char text[]{"Hello from the C API"};
    const hello::Message message{1, text};

    if (!factory) {
        fprintf(stderr, "Getting the participant factory failed\n");
        return 1;
    }

    participant = dds_DomainParticipantFactory_create_participant(
        factory, hello::domain, &dds_PARTICIPANT_QOS_DEFAULT, nullptr, 0);
    if (!participant) {
        fprintf(stderr, "Creating the participant failed\n");
        goto cleanup;
    }

    support = dds::static_reflection::type_support<hello::Message>{}.handle();
    if (!support) {
        fprintf(stderr, "Creating TypeSupport failed\n");
        goto cleanup;
    }
    name = dds_TypeSupport_get_type_name(support);
    if (!name || dds_TypeSupport_register_type(support, participant, name) != dds_RETCODE_OK) {
        fprintf(stderr, "Registering the type failed\n");
        goto cleanup;
    }

    topic = dds_DomainParticipant_create_topic(
        participant, hello::topic, name, &dds_TOPIC_QOS_DEFAULT, nullptr, 0);
    if (!topic) {
        fprintf(stderr, "Creating the topic failed\n");
        goto cleanup;
    }

    publisher = dds_DomainParticipant_create_publisher(
        participant, &dds_PUBLISHER_QOS_DEFAULT, nullptr, 0);
    if (!publisher) {
        fprintf(stderr, "Creating the publisher failed\n");
        goto cleanup;
    }

    qos.reliability.kind = dds_RELIABLE_RELIABILITY_QOS;
    writer = dds_Publisher_create_datawriter(publisher, topic, &qos, nullptr, 0);
    if (!writer) {
        fprintf(stderr, "Creating the writer failed\n");
        goto cleanup;
    }

    for (int attempt{0}; attempt < hello::timeout * 10; ++attempt) {
        if (dds_DataWriter_get_publication_matched_status(writer, &status) != dds_RETCODE_OK) {
            fprintf(stderr, "Getting the publication match status failed\n");
            goto cleanup;
        }
        if (status.current_count > 0) {
            break;
        }
        dds_Time_sleep(&delay);
    }
    if (status.current_count == 0) {
        fprintf(stderr, "Timed out waiting for a subscriber\n");
        goto cleanup;
    }

    if (dds_DataWriter_write(writer, &message, dds_HANDLE_NIL) != dds_RETCODE_OK) {
        fprintf(stderr, "Writing the sample failed\n");
        goto cleanup;
    }
    if (dds_DataWriter_wait_for_acknowledgments(writer, &timeout) != dds_RETCODE_OK) {
        fprintf(stderr, "Waiting for acknowledgments failed\n");
        goto cleanup;
    }

    printf("Sent %d: %s\n", message.id, message.text);
    result = 0;

cleanup:
    dds_DomainParticipantFactory_shutdown();
    return result;
}
