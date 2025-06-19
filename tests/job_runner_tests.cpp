// fatxgui's job runner: what happens when a job's work throws

#include <gtest/gtest.h>
#include <future>
#include <memory>
#include <stdexcept>
#include <string>
#include "job_runner.hpp"

using namespace fatxgui;

namespace
{

class TestWork : public JobWork
{
  public:
    TestWork(bool fails, bool *finished) : m_fails(fails), m_finished(finished)
    {
    }
    void Run(FatxProgress &) override
    {
        if (m_fails)
        {
            throw std::runtime_error("no such luck");
        }
    }
    void OnFinished() override
    {
        *m_finished = true;
    }

  private:
    const bool m_fails;
    bool *const m_finished;
};

// Runs one job to its end
class JobRunnerTest : public testing::Test
{
  protected:
    void RunJob(bool fails)
    {
        std::promise<void> done;
        JobRunner jobs([&done]() { done.set_value(); }, [this](const std::string &why) { m_failure = why; });
        jobs.Start("Test", true, std::make_unique<TestWork>(fails, &m_finished));
        done.get_future().wait();
        EXPECT_TRUE(jobs.CollectFinished());
        EXPECT_FALSE(jobs.Busy());
    }

    bool m_finished = false;
    std::string m_failure;
};

} // namespace

TEST_F(JobRunnerTest, WorkThatThrowsIsReported)
{
    RunJob(true);
    EXPECT_EQ(m_failure, "Stopped: no such luck");
}

TEST_F(JobRunnerTest, WorkThatThrowsNeverGoesOnToWhatFollowsIt)
{
    RunJob(true);
    EXPECT_FALSE(m_finished);
}

TEST_F(JobRunnerTest, WorkThatEndsGoesOnToWhatFollowsIt)
{
    RunJob(false);
    EXPECT_TRUE(m_finished);
}
