// ============================================================
// NS-3 : 6LoWPAN over IEEE 802.15.4
// ============================================================
//
// SCENARIO:
// - 5 Sensor Nodes
// - IEEE 802.15.4 (LR-WPAN)
// - 6LoWPAN Adaptation Layer
// - IPv6 Communication
// - UDP Traffic from Sensors -> Sink Node
// - Packet Delivery Measurement
//
// ============================================================
// SAVE FILE AS:
// scratch/sixlowpan.cc
// ============================================================
//
// ============================================================
// RUN COMMAND (UBUNTU / WSL)
// ============================================================
//
// cd ~/ns-3-dev
//
// OR
//
// cd /mnt/c/Users/Saina/ns-3-dev
//
// RUN:
//
// ./ns3 run scratch/sixlowpan
//
// ============================================================
// OUTPUT FILES GENERATED
// ============================================================
//
// sixlowpan-animation.xml
// rx_plot_saina.txt
// delay_plot_saina.txt
// performance_summary_saina.txt
//
// ============================================================
// OPEN NETANIM
// ============================================================
//
// netanim
//
// THEN:
//
// File -> Open -> sixlowpan-animation.xml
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
// data = pd.read_csv(
//     "rx_plot_saina.txt",
//     sep=" ",
//     names=["Time", "Packets"]
// )
//
// plt.plot(data["Time"], data["Packets"])
//
// plt.xlabel("Time")
// plt.ylabel("Packets Received")
// plt.title("6LoWPAN Packet Reception")
//
// plt.show()
//
// ============================================================

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/lr-wpan-module.h"
#include "ns3/sixlowpan-module.h"
#include "ns3/applications-module.h"
#include "ns3/mobility-module.h"
#include "ns3/netanim-module.h"
#include "ns3/energy-module.h"

#include <fstream>
#include <map>

using namespace ns3;

// ============================================================
// GLOBAL VARIABLES
// ============================================================

// Total packets sent
static uint32_t packetsSent = 0;

// Total packets received
static uint32_t packetsReceived = 0;

// Total delay
static double totalDelay = 0.0;

// Total bytes received
static uint64_t totalBytesReceived = 0;

// Energy consumed per packet
static const double ENERGY_PER_PACKET_J = 0.05;

// Store send time of packets
static std::map<uint64_t, Time> sendTime;

// Output files
std::ofstream rxPlot("rx_plot_saina.txt");

std::ofstream delayPlot("delay_plot_saina.txt");

std::ofstream summaryFile(
    "performance_summary_saina.txt",
    std::ios::app);

// ============================================================
// TX CALLBACK
// ============================================================

void TxCallback(Ptr<const Packet> packet)
{
    packetsSent++;

    sendTime[packet->GetUid()] =
        Simulator::Now();
}

// ============================================================
// RX CALLBACK
// ============================================================

void RxCallback(
    Ptr<const Packet> packet,
    const Address &)
{
    packetsReceived++;

    totalBytesReceived +=
        packet->GetSize();

    // Calculate delay
    if (sendTime.count(packet->GetUid()))
    {
        double delay =
            (Simulator::Now() -
             sendTime[packet->GetUid()])
                .GetSeconds();

        totalDelay += delay;

        // Store delay values
        delayPlot
            << Simulator::Now().GetSeconds()
            << " "
            << delay
            << std::endl;
    }

    // Store received packet values
    rxPlot
        << Simulator::Now().GetSeconds()
        << " "
        << packetsReceived
        << std::endl;
}

// ============================================================
// MAIN FUNCTION
// ============================================================

int main(int argc, char *argv[])
{
    // Number of sensor nodes
    uint32_t nSensors = 5;

    // Simulation time
    double simTime = 30.0;

    // Create nodes
    NodeContainer nodes;

    // 1 Sink + 5 Sensors
    nodes.Create(nSensors + 1);

    // ========================================================
    // MOBILITY
    // ========================================================

    MobilityHelper mobility;

    mobility.SetPositionAllocator(
        "ns3::GridPositionAllocator",
        "MinX",
        DoubleValue(0.0),

        "MinY",
        DoubleValue(0.0),

        "DeltaX",
        DoubleValue(20.0),

        "DeltaY",
        DoubleValue(20.0),

        "GridWidth",
        UintegerValue(3),

        "LayoutType",
        StringValue("RowFirst"));

    mobility.SetMobilityModel(
        "ns3::ConstantPositionMobilityModel");

    mobility.Install(nodes);

    // ========================================================
    // LR-WPAN
    // ========================================================

    LrWpanHelper lrWpan;

    NetDeviceContainer lrwpanDevices =
        lrWpan.Install(nodes);

    for (uint32_t i = 0;
         i < lrwpanDevices.GetN();
         i++)
    {
        auto dev =
            DynamicCast<
                lrwpan::LrWpanNetDevice>(
                lrwpanDevices.Get(i));

        dev->GetMac()->SetPanId(0);

        dev->GetMac()->SetShortAddress(
            Mac16Address(i + 1));
    }

    // ========================================================
    // 6LoWPAN
    // ========================================================

    SixLowPanHelper sixlowpan;

    NetDeviceContainer sixDevices =
        sixlowpan.Install(
            lrwpanDevices);

    // ========================================================
    // INTERNET STACK
    // ========================================================

    InternetStackHelper internet;

    internet.SetIpv4StackInstall(false);

    internet.Install(nodes);

    // ========================================================
    // IPV6 ADDRESSING
    // ========================================================

    Ipv6AddressHelper ipv6;

    ipv6.SetBase(
        Ipv6Address("2001:db8::"),
        Ipv6Prefix(64));

    Ipv6InterfaceContainer interfaces =
        ipv6.Assign(sixDevices);

    for (uint32_t i = 0;
         i < interfaces.GetN();
         i++)
    {
        interfaces.SetForwarding(i, true);

        interfaces.SetDefaultRouteInAllNodes(i);
    }

    // ========================================================
    // ENERGY MODEL
    // ========================================================

    BasicEnergySourceHelper energy;

    energy.Set(
        "BasicEnergySourceInitialEnergyJ",
        DoubleValue(100.0));

    energy.Install(nodes);

    // ========================================================
    // UDP SINK NODE
    // ========================================================

    uint16_t port = 5683;

    PacketSinkHelper sink(
        "ns3::UdpSocketFactory",

        Inet6SocketAddress(
            Ipv6Address::GetAny(),
            port));

    auto sinkApp =
        sink.Install(nodes.Get(0));

    sinkApp.Start(Seconds(1));

    sinkApp.Stop(Seconds(simTime));

    auto ps =
        DynamicCast<PacketSink>(
            sinkApp.Get(0));

    ps->TraceConnectWithoutContext(
        "Rx",
        MakeCallback(&RxCallback));

    // ========================================================
    // SENSOR NODE TRAFFIC
    // ========================================================

    OnOffHelper client(
        "ns3::UdpSocketFactory",

        Inet6SocketAddress(
            interfaces.GetAddress(0, 1),
            port));

    client.SetAttribute(
        "PacketSize",
        UintegerValue(40));

    client.SetAttribute(
        "DataRate",
        StringValue("2kbps"));

    ApplicationContainer apps;

    for (uint32_t i = 1;
         i < nodes.GetN();
         i++)
    {
        apps.Add(
            client.Install(nodes.Get(i)));
    }

    apps.Start(Seconds(2));

    apps.Stop(Seconds(simTime - 1));

    // TX callback connection
    for (uint32_t i = 0;
         i < apps.GetN();
         i++)
    {
        apps.Get(i)->TraceConnectWithoutContext(
            "Tx",
            MakeCallback(&TxCallback));
    }

    // ========================================================
    // NETANIM
    // ========================================================

    AnimationInterface anim(
        "sixlowpan-animation.xml");

    anim.EnablePacketMetadata(true);

    anim.UpdateNodeDescription(
        0,
        "Sink");

    for (uint32_t i = 1;
         i <= nSensors;
         i++)
    {
        anim.UpdateNodeDescription(
            i,
            "Sensor");
    }

    // ========================================================
    // RUN SIMULATION
    // ========================================================

    Simulator::Stop(
        Seconds(simTime));

    Simulator::Run();

    // ========================================================
    // FINAL METRICS
    // ========================================================

    double pdr =
        (double)packetsReceived /
        packetsSent *
        100.0;

    double avgDelay =
        totalDelay /
        packetsReceived;

    double throughput =
        (totalBytesReceived * 8.0) /
        simTime /
        1000;

    double energyUsed =
        packetsSent *
        ENERGY_PER_PACKET_J;

    std::cout
        << "\n===== FINAL RESULTS =====\n";

    std::cout
        << "PDR (%) : "
        << pdr
        << "\n";

    std::cout
        << "Average Delay (s) : "
        << avgDelay
        << "\n";

    std::cout
        << "Throughput (kbps) : "
        << throughput
        << "\n";

    std::cout
        << "Energy Used (J) : "
        << energyUsed
        << "\n";

    // Save summary
    summaryFile
        << pdr << " "
        << avgDelay << " "
        << throughput << " "
        << energyUsed
        << std::endl;

    summaryFile.close();

    // Destroy simulator
    Simulator::Destroy();

    return 0;
}