// ============================================================
// MQTT Publish-Subscribe Simulation using NS-3
// ============================================================
//
// FILE NAME:
// mqtt.cc
//
// SAVE LOCATION:
// ns-3-dev/scratch/mqtt.cc
//
// ============================================================
// RUN COMMAND IN UBUNTU / WSL
// ============================================================
//
// STEP 1:
// cd ~/ns-3-dev
//
// OR if inside Windows folder through WSL:
//
// cd /mnt/c/Users/Saina/ns-3-dev
//
// STEP 2:
// ./ns3 run scratch/mqtt
//
// ============================================================
// OUTPUT FILES GENERATED
// ============================================================
//
// mqtt-animation.xml
// uplink_broker.csv
// downlink_broker.csv
//
// ============================================================
// OPEN NETANIM IN UBUNTU
// ============================================================
//
// netanim
//
// THEN:
// File -> Open -> mqtt-animation.xml
//
// ============================================================
// PYTHON GRAPH PLOTTING
// ============================================================
//
// RUN:
//
// python3
//
// THEN PASTE:
//
// import pandas as pd
// import matplotlib.pyplot as plt
//
// data = pd.read_csv("uplink_broker.csv")
//
// plt.plot(data["Time"], data["Packets"])
//
// plt.xlabel("Time")
// plt.ylabel("Packets")
// plt.title("MQTT Packet Transmission")
//
// plt.show()
//
// ============================================================

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/applications-module.h"
#include "ns3/csma-module.h"
#include "ns3/netanim-module.h"

#include <fstream>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("MqttLab");

// CSV output files
std::ofstream uplinkFile;
std::ofstream downlinkFile;

// ============================================================
// MQTT BROKER
// ============================================================

class MqttBroker : public Application
{
public:
    MqttBroker() : m_packetCount(0) {}

    virtual ~MqttBroker()
    {
        uplinkFile.close();
        downlinkFile.close();
    }

private:
    Ptr<Socket> m_socket;
    uint32_t m_packetCount;

    virtual void StartApplication()
    {
        // Create TCP socket
        m_socket = Socket::CreateSocket(
            GetNode(),
            TcpSocketFactory::GetTypeId());

        // Bind MQTT broker to port 1883
        InetSocketAddress local =
            InetSocketAddress(
                Ipv4Address::GetAny(),
                1883);

        m_socket->Bind(local);

        // Listen for publishers
        m_socket->Listen();

        // Accept connection callback
        m_socket->SetAcceptCallback(
            MakeNullCallback<bool,
                             Ptr<Socket>,
                             const Address &>(),
            MakeCallback(
                &MqttBroker::HandleAccept,
                this));
    }

    void HandleAccept(
        Ptr<Socket> socket,
        const Address &from)
    {
        // Receive callback
        socket->SetRecvCallback(
            MakeCallback(
                &MqttBroker::HandleRead,
                this));
    }

    void HandleRead(Ptr<Socket> socket)
    {
        Ptr<Packet> packet;

        while ((packet = socket->Recv()))
        {
            m_packetCount++;

            double time =
                Simulator::Now().GetSeconds();

            // Store uplink packet data
            uplinkFile
                << time
                << ","
                << m_packetCount
                << std::endl;

            // Store downlink packet data
            downlinkFile
                << time
                << ","
                << m_packetCount
                << std::endl;

            NS_LOG_INFO(
                "Broker received packet count = "
                << m_packetCount);
        }
    }
};

// ============================================================
// MQTT PUBLISHER
// ============================================================

class MqttPublisher : public Application
{
public:
    void Setup(Ipv4Address brokerIp)
    {
        m_brokerIp = brokerIp;
    }

private:
    Ptr<Socket> m_socket;
    Ipv4Address m_brokerIp;

    virtual void StartApplication()
    {
        // Create TCP socket
        m_socket = Socket::CreateSocket(
            GetNode(),
            TcpSocketFactory::GetTypeId());

        // Connect to broker
        InetSocketAddress remote =
            InetSocketAddress(
                m_brokerIp,
                1883);

        m_socket->Connect(remote);

        // Schedule message publish
        Simulator::Schedule(
            Seconds(2.0),
            &MqttPublisher::PublishMessage,
            this);
    }

    void PublishMessage()
    {
        // Create packet
        Ptr<Packet> packet =
            Create<Packet>(50);

        // Send packet
        m_socket->Send(packet);

        NS_LOG_INFO(
            "Publisher sent packet");

        // QoS simulation using duplicate packet
        Simulator::Schedule(
            MilliSeconds(10),
            &MqttPublisher::SendDuplicate,
            this,
            packet->Copy());
    }

    void SendDuplicate(Ptr<Packet> packet)
    {
        m_socket->Send(packet);

        NS_LOG_INFO(
            "Duplicate packet sent");
    }
};

// ============================================================
// MQTT SUBSCRIBER
// ============================================================

class MqttSubscriber : public Application
{
public:
    virtual void StartApplication()
    {
        Ptr<Socket> socket =
            Socket::CreateSocket(
                GetNode(),
                TcpSocketFactory::GetTypeId());

        InetSocketAddress local =
            InetSocketAddress(
                Ipv4Address::GetAny(),
                0);

        socket->Bind(local);
    }
};

// ============================================================
// MAIN FUNCTION
// ============================================================

int main(int argc, char *argv[])
{
    // Enable logs
    LogComponentEnable(
        "MqttLab",
        LOG_LEVEL_INFO);

    // Open CSV files
    uplinkFile.open(
        "uplink_broker.csv");

    downlinkFile.open(
        "downlink_broker.csv");

    // CSV headers
    uplinkFile
        << "Time,Packets\n";

    downlinkFile
        << "Time,Packets\n";

    // Create IoT nodes
    NodeContainer nodes;
    nodes.Create(5);

    // Create CSMA network
    CsmaHelper csma;

    csma.SetChannelAttribute(
        "DataRate",
        StringValue("5Mbps"));

    csma.SetChannelAttribute(
        "Delay",
        TimeValue(MilliSeconds(2)));

    // Install network devices
    NetDeviceContainer devices =
        csma.Install(nodes);

    // Install TCP/IP stack
    InternetStackHelper internet;
    internet.Install(nodes);

    // Assign IP addresses
    Ipv4AddressHelper ipv4;

    ipv4.SetBase(
        "10.1.1.0",
        "255.255.255.0");

    Ipv4InterfaceContainer interfaces =
        ipv4.Assign(devices);

    // Create MQTT Broker
    Ptr<MqttBroker> broker =
        CreateObject<MqttBroker>();

    nodes.Get(0)->AddApplication(
        broker);

    broker->SetStartTime(
        Seconds(1.0));

    broker->SetStopTime(
        Seconds(10.0));

    // Create Publishers
    for (int i = 1; i <= 2; i++)
    {
        Ptr<MqttPublisher> publisher =
            CreateObject<MqttPublisher>();

        publisher->Setup(
            interfaces.GetAddress(0));

        nodes.Get(i)->AddApplication(
            publisher);

        publisher->SetStartTime(
            Seconds(2.0));

        publisher->SetStopTime(
            Seconds(10.0));
    }

    // Create Subscribers
    for (int i = 3; i <= 4; i++)
    {
        Ptr<MqttSubscriber> subscriber =
            CreateObject<MqttSubscriber>();

        nodes.Get(i)->AddApplication(
            subscriber);

        subscriber->SetStartTime(
            Seconds(1.5));

        subscriber->SetStopTime(
            Seconds(10.0));
    }

    // Generate NetAnim XML
    AnimationInterface anim(
        "mqtt-animation.xml");

    // Node positions
    anim.SetConstantPosition(
        nodes.Get(0), 10, 20);

    anim.SetConstantPosition(
        nodes.Get(1), 5, 30);

    anim.SetConstantPosition(
        nodes.Get(2), 5, 10);

    anim.SetConstantPosition(
        nodes.Get(3), 20, 30);

    anim.SetConstantPosition(
        nodes.Get(4), 20, 10);

    // Stop simulation
    Simulator::Stop(
        Seconds(10.0));

    // Run simulation
    Simulator::Run();

    // Destroy simulation
    Simulator::Destroy();

    return 0;
}