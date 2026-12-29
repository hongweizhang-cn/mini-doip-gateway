# ISO 13400 Reference Standards

The PDF files in this directory are local reference copies for development and
standards review. They are not project implementation artifacts and should not
be added to Git or redistributed. Do not copy their contents into project
documentation; cite relevant editions, clauses, requirements, tables, and
figures instead.

| File | Edition / publication date | Scope and use in this project |
|---|---|---|
| `ISO 13400-1-2011.pdf` | First edition, 2011-10-15 | *Road vehicles — Diagnostic communication over Internet Protocol (DoIP) — Part 1: General information and use case definition.* General DoIP concepts, diagnostic network architecture, Gateway concepts, and use cases. Background material; not the primary source for protocol behavior. |
| `ISO 13400-2-2019.pdf` | Second edition, 2019-12 | *Road vehicles — Diagnostic communication over Internet Protocol (DoIP) — Part 2: Transport protocol and network layer services.* TCP/IP and UDP-based DoIP transport and network-layer services. **Primary normative reference for this project's protocol implementation**, including Routing Activation. |
| `ISO 13400-3-2016.pdf` | Second edition, 2016-11-15 | *Road vehicles — Diagnostic communication over Internet Protocol (DoIP) — Part 3: Wired vehicle interface based on IEEE 802.3.* Wired vehicle interface based on IEEE 802.3, including physical/data-link interface topics and Ethernet Activation Line. Hardware/interface background, not application-layer Routing Activation policy. |
| `ISO 13400-4-2016.pdf` | First edition, 2016-03-15 | *Road vehicles — Diagnostic communication over Internet Protocol (DoIP) — Part 4: Ethernet-based high-speed data link connector.* Diagnostic Ethernet connector, contact assignment, and electrical requirements. Connector/hardware reference; not DoIP application or transport protocol behavior. |

## Edition and scope notes

- Use ISO 13400-2:2019 for current DoIP protocol design unless a project
  decision explicitly documents another applicable edition.
- ISO 13400-1:2011 is an earlier edition. Its foreword describes the state of
  the series at that time; do not treat that historical description as a
  current series inventory.
- The ISO 13400-4:2016 foreword describes Part 3 as under preparation, while
  the local Part 3:2016 document is a published second edition. Treat this as
  edition/foreword context, not as a reason to merge connector requirements
  with Part 2 protocol requirements.
- These references do not establish that the project implements the complete
  ISO 13400 series or is fully compliant with any part.

