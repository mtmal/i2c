////////////////////////////////////////////////////////////////////////////////
// Copyright (C) 2022 Mateusz Malinowski
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
////////////////////////////////////////////////////////////////////////////////

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <sys/ioctl.h>
#include <syslog.h>
#include <unistd.h>
#include "i2c.h"

namespace
{
/**
 * Runs an I2C_RDWR transaction, retrying if interrupted by a signal.
 *  @return true if all messages were transferred.
 */
bool transfer(const int fd, struct i2c_msg* msgs, const uint32_t count)
{
    struct i2c_rdwr_ioctl_data data;
    data.msgs = msgs;
    data.nmsgs = count;
    int ret;
    do
    {
        ret = ioctl(fd, I2C_RDWR, &data);
    } while (ret < 0 && errno == EINTR);
    return ret == static_cast<int>(count);
}
} /* end of anonymous namespace */

I2C::I2C(): mSerial(-1)
{
}

I2C::~I2C()
{
    closeSerialPort();
}

bool I2C::openSerialPort(const char* device)
{
    // make sure the device is closed before opening a new one
    closeSerialPort();
    mSerial = open(device, O_RDWR | O_CLOEXEC);
    return mSerial >= 0;
}

void I2C::closeSerialPort()
{
    if (mSerial >= 0)
    {
        close(mSerial);
        mSerial = -1;
    }
}

uint8_t I2C::readByte(const uint8_t deviceAddr, const uint8_t regAddr) const
{
    uint8_t value = 0;
    static_cast<void>(readByte(deviceAddr, regAddr, value));
    return value;
}

bool I2C::readByte(const uint8_t deviceAddr, const uint8_t regAddr, uint8_t& value) const
{
    return readNBytes(deviceAddr, regAddr, 1, &value);
}

bool I2C::readNBytes(const uint8_t deviceAddr, const uint8_t regAddr, const uint8_t length, uint8_t data[]) const
{
    uint8_t reg = regAddr;
    struct i2c_msg msgs[2];
    msgs[0].addr  = deviceAddr;
    msgs[0].flags = 0;
    msgs[0].len   = 1;
    msgs[0].buf   = &reg;
    msgs[1].addr  = deviceAddr;
    msgs[1].flags = I2C_M_RD;
    msgs[1].len   = length;
    msgs[1].buf   = data;

    if (mSerial >= 0 && transfer(mSerial, msgs, 2))
    {
        return true;
    }
    syslog(LOG_ERR, "Failed to read %d bytes from device %02x, address: %02x: %s", length, deviceAddr, regAddr, strerror(errno));
    memset(data, 0, length * sizeof(uint8_t));
    return false;
}

bool I2C::writeByte(const uint8_t deviceAddr, const uint8_t regAddr, const uint8_t value) const
{
    uint8_t buf[2] = {regAddr, value};
    return writeData(deviceAddr, 2, buf);
}

bool I2C::writeData(const uint8_t deviceAddr, const uint8_t length, const uint8_t data[]) const
{
    struct i2c_msg msg;
    msg.addr  = deviceAddr;
    msg.flags = 0;
    msg.len   = length;
    msg.buf   = const_cast<uint8_t*>(data);

    if (mSerial >= 0 && transfer(mSerial, &msg, 1))
    {
        return true;
    }
    syslog(LOG_ERR, "Failed to write %d bytes to device: %02x, address: %02x: %s", length, deviceAddr, length > 0 ? data[0] : 0, strerror(errno));
    return false;
}
