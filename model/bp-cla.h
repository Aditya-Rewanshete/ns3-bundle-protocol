#ifndef BP_CLA_H
#define BP_CLA_H

/**
 * \file bp-cla.h
 * \brief Abstract Convergence Layer Adapter (CLA) base class.
 *
 * RFC 5050 §7: The convergence layer is responsible for sending and
 * receiving bundles between nodes using an underlying protocol.
 *
 * Concrete CLAs (UDP, TCP, LTP) derive from this class and implement
 * SendBundle(). The BPA registers a receive callback via SetReceiveCallback().
 *
 * The CLA is intentionally kept thin. It does NOT know about routing;
 * the BPA decides which CLA to use for a given next-hop endpoint.
 */

#include "bp-bundle.h"
#include "ns3/object.h"
#include "ns3/node.h"
#include <functional>
#include <string>

namespace ns3 {
namespace dtn {

/**
 * \class ConvergenceLayerAdapter
 * \brief Abstract base for all CLAs.
 */
class ConvergenceLayerAdapter : public Object
{
public:
    static TypeId GetTypeId();

    // ── Callbacks provided by the BPA ─────────────────────────────────────────

    /**
     * \brief Called by the CLA when a bundle has been fully received.
     * \param bundle  The received bundle (primary header already parsed).
     */
    using ReceiveCallback = std::function<void(BundlePtr bundle)>;

    /**
     * \brief Called by the CLA when a send operation completes (success or fail).
     * \param bundle   The bundle that was being sent.
     * \param success  True if successfully sent to next hop.
     */
    using SendCompleteCallback = std::function<void(BundlePtr bundle, bool success)>;

    void SetReceiveCallback(ReceiveCallback cb)      { m_recvCb = cb; }
    void SetSendCompleteCallback(SendCompleteCallback cb) { m_sendCb = cb; }

    // ── Interface the BPA calls ───────────────────────────────────────────────

    /**
     * \brief Attach this CLA to a node (called by BpAgent during setup).
     */
    virtual void SetNode(Ptr<Node> node) { m_node = node; }

    /**
     * \brief Send a bundle to a next-hop endpoint.
     *
     * The CLA resolves the endpoint ID to an IP address (or other address)
     * and transmits the serialized bundle. When done, it calls
     * SendCompleteCallback.
     *
     * \param bundle      Bundle to send.
     * \param nextHopEid  EID of the next-hop node.
     */
    virtual void SendBundle(BundlePtr bundle, const EndpointId& nextHopEid) = 0;

    /**
     * \brief Start listening for incoming bundles.
     */
    virtual void StartListening() = 0;

    /**
     * \brief Stop the CLA (called on simulation teardown).
     */
    virtual void Stop() = 0;

    /**
     * \brief Return a human-readable name, e.g. "udp", "tcp", "ltp".
     */
    virtual std::string GetClaName() const = 0;

protected:
    /** Fire the receive callback. Derived classes call this on bundle receipt. */
    void NotifyBundleReceived(BundlePtr bundle)
    {
        if (m_recvCb) m_recvCb(bundle);
    }

    /** Fire the send-complete callback. */
    void NotifySendComplete(BundlePtr bundle, bool success)
    {
        if (m_sendCb) m_sendCb(bundle, success);
    }

    Ptr<Node>            m_node;
    ReceiveCallback      m_recvCb;
    SendCompleteCallback m_sendCb;
};

} // namespace dtn
} // namespace ns3

#endif // BP_CLA_H
