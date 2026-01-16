How to test my project:

1.Install all that needed in a terminal:
sudo apt update
sudo apt install -y \
  build-essential \
  cmake \
  qtbase5-dev \
  qtbase5-dev-tools \
  wireshark

2.compile all files with instruction:
make
in the repository <../tank_game>, in a terminal.

3.---- run helpers ----
to test UDP (one client with one server):
Open a terminal in the repository <../tank_game>:
make run_server_UDP
Open another terminal in the repository <../tank_game>:
make run_client_UDP

to test TCP (one client with one server):
Open a terminal in the repository <../tank_game>:
make run_server_TCP_1
Open another terminal in the repository <../tank_game>:
make run_client_TCP_1

to test TCP (multiclient with one server):
Open a terminal in the repository <../tank_game>:
make run_server_TCP_MANY
Open other terminals in the repository <../tank_game>:
make run_client_TCP_MANY

to clean up all build files:
make clean

4.If you can't open the files of flows captured by wireshark:

When working on Linux systems (Ubuntu), capture files (.pcapng) are often generated using privileged tools such as tcpdump or Wireshark, which typically run with sudo.
As a result, these files are usually owned by root, and a regular user cannot modify their permissions directly.
Attempting to change permissions without ownership may result in the following error:

Operation not permitted

To resolve this issue, follow the steps below.

1.Change the file owner to the current user
sudo chown username:username one-to-one-TCP_capture.pcapng
sudo chown username:username multi-to-one-TCP_capture.pcapng
sudo chown username:username udp_capture.pcapng
replace uername by your username.

2.Grant full access permissions to the file owner
chmod u+rwx one-to-one-TCP_capture.pcapng
chmod u+rwx multi-to-one-TCP_capture.pcapng
chmod u+rwx udp_capture.pcapng


thank you!

