#pragma once
#include "standard/web/contracts.hpp"

namespace hap::rt::lib::http {
struct Endpoint {
    Operation op;
    std::string kind;
    V action, validation, screen, options;
    V form;
    Response asset;
    std::map<int, std::string> failures;
    bool effect = false;
    Endpoint(const V& data, const V& verified);
};
struct Gateway final : Application {
    std::shared_ptr<auth::Authority> identity;
    V duplex, contracts;
    Routes tree;
    std::vector<Endpoint> routes;
    std::set<std::string> origins;
    std::map<std::string, std::pair<Monotonic::time_point, size_t>> quotas;
    std::mutex guard;
    Gateway(const V& plan, Site site, std::shared_ptr<auth::Authority> authority = {});
    Response dispatch(Delivery& delivery, Site site) override;
    Response handle(Delivery& delivery, const std::shared_ptr<auth::Binding>& actor, Site site);
    void admit(const Delivery& delivery);
    void policies(const V& settings);
    void mount(const V& entry, Site site);
};
using LocalClient = std::shared_ptr<Local>;
V browser_client(const LocalClient& port, const Fixture& fixture);
Response page(const Endpoint& endpoint, Delivery& delivery, const V& input,
              const std::shared_ptr<auth::Binding>& actor, Site site);
Response live(const Endpoint& endpoint, Delivery& delivery, const std::shared_ptr<auth::Binding>& actor,
              const Limits& limits, const V& driver, Site site);
} // namespace hap::rt::lib::http
